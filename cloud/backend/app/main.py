from __future__ import annotations

import os
import socket
import time
from typing import Any, Dict, List

from fastapi import FastAPI, HTTPException, Request, Response
from fastapi.middleware.cors import CORSMiddleware
from fastapi.responses import HTMLResponse, JSONResponse
from prometheus_client import CONTENT_TYPE_LATEST, Counter, Gauge, Histogram, generate_latest

from .dashboard import DASHBOARD_HTML
from .db import CloudStore
from .models import (
    EventRecord,
    LeaderboardEntry,
    LiveTuningState,
    LiveTuningUpdate,
    RunSubmitIn,
    TelemetryEventIn,
)

HTTP_REQUESTS_TOTAL = Counter(
    "ascension_http_requests_total",
    "Total HTTP requests served by the Ascension Cloud API",
    ["method", "endpoint", "status_code"],
)
HTTP_REQUEST_LATENCY = Histogram(
    "ascension_http_request_duration_seconds",
    "HTTP request latency in seconds",
    ["endpoint"],
)
TELEMETRY_EVENTS_TOTAL = Counter(
    "ascension_telemetry_events_total",
    "Gameplay telemetry events ingested from UE 5.8 clients",
    ["event_type"],
)
RUNS_COMPLETED_TOTAL = Counter(
    "ascension_runs_completed_total",
    "Total completed speedruns recorded",
    ["preset_name"],
)
PLAYER_DEATHS_TOTAL = Counter(
    "ascension_player_deaths_total",
    "Total player deaths ingested",
)
BEST_CLEAR_TIME_SECONDS = Gauge(
    "ascension_best_clear_time_seconds",
    "Fastest recorded speedrun clear time in seconds",
)
ACTIVE_GRAVITY_MULT = Gauge(
    "ascension_tuning_gravity_multiplier",
    "Current cloud live-tuning gravity multiplier",
)
ACTIVE_SPEED_MULT = Gauge(
    "ascension_tuning_speed_multiplier",
    "Current cloud live-tuning speed multiplier",
)


def create_app(store: CloudStore | None = None) -> FastAPI:
    app = FastAPI(
        title="Ascension Cloud Backend",
        description="Kubernetes microservice for UE 5.8 Ascension telemetry, speedrun leaderboard, and live tuning.",
        version="1.0.0",
    )
    app.add_middleware(
        CORSMiddleware,
        allow_origins=["*"],
        allow_methods=["*"],
        allow_headers=["*"],
    )

    cloud_store = store or CloudStore()
    app.state.store = cloud_store
    pod_name = os.getenv("HOSTNAME", socket.gethostname())

    # Initialize Prometheus gauges from persisted state
    try:
        tuning_init = cloud_store.get_tuning()
        ACTIVE_GRAVITY_MULT.set(tuning_init.gravity_multiplier)
        ACTIVE_SPEED_MULT.set(tuning_init.speed_multiplier)
        summary_init = cloud_store.get_stats_summary()
        if summary_init.get("best_clear_time_sec") is not None:
            BEST_CLEAR_TIME_SECONDS.set(float(summary_init["best_clear_time_sec"]))
    except Exception:
        pass

    @app.middleware("http")
    async def prometheus_middleware(request: Request, call_next):
        start = time.perf_counter()
        endpoint = request.url.path
        try:
            response = await call_next(request)
            status_code = str(response.status_code)
            return response
        finally:
            elapsed = time.perf_counter() - start
            if endpoint != "/metrics":
                HTTP_REQUEST_LATENCY.labels(endpoint=endpoint).observe(elapsed)
                # Note: status_code defaults to 500 if exception bubbled
                code_str = locals().get("status_code", "500")
                HTTP_REQUESTS_TOTAL.labels(
                    method=request.method,
                    endpoint=endpoint,
                    status_code=code_str,
                ).inc()

    @app.get("/", response_class=HTMLResponse)
    def index():
        return HTMLResponse(DASHBOARD_HTML)

    @app.get("/healthz")
    def healthz() -> Dict[str, Any]:
        return {"status": "ok", "pod": pod_name}

    @app.get("/readyz")
    def readyz():
        db_ok, redis_ok, backend_mode = cloud_store.ping()
        payload = {
            "status": "ready" if db_ok else "degraded",
            "database_ok": db_ok,
            "redis_ok": redis_ok,
            "storage_backend": backend_mode,
            "pod": pod_name,
        }
        if not db_ok:
            return JSONResponse(status_code=503, content=payload)
        return payload

    @app.get("/metrics")
    def metrics():
        return Response(content=generate_latest(), media_type=CONTENT_TYPE_LATEST)

    @app.get("/api/v1/tuning", response_model=LiveTuningState)
    def get_tuning():
        return cloud_store.get_tuning()

    @app.put("/api/v1/tuning", response_model=LiveTuningState)
    def put_tuning(patch: LiveTuningUpdate):
        updated = cloud_store.update_tuning(patch)
        ACTIVE_GRAVITY_MULT.set(updated.gravity_multiplier)
        ACTIVE_SPEED_MULT.set(updated.speed_multiplier)
        return updated

    @app.post("/api/v1/events", response_model=EventRecord, status_code=201)
    def post_event(evt: TelemetryEventIn):
        saved = cloud_store.record_event(evt)
        TELEMETRY_EVENTS_TOTAL.labels(event_type=evt.event_type).inc()
        if evt.event_type == "player_died":
            PLAYER_DEATHS_TOTAL.inc()
        return saved

    @app.get("/api/v1/events", response_model=List[EventRecord])
    def list_events(limit: int = 25):
        return cloud_store.get_recent_events(limit=limit)

    @app.post("/api/v1/runs", response_model=LeaderboardEntry, status_code=201)
    def post_run(run: RunSubmitIn):
        if run.duration_sec <= 0.0:
            raise HTTPException(status_code=400, detail="duration_sec must be positive")
        entry = cloud_store.submit_run(run)
        RUNS_COMPLETED_TOTAL.labels(preset_name=run.preset_name).inc()
        stats = cloud_store.get_stats_summary()
        if stats.get("best_clear_time_sec") is not None:
            BEST_CLEAR_TIME_SECONDS.set(float(stats["best_clear_time_sec"]))
        return entry

    @app.get("/api/v1/leaderboard", response_model=List[LeaderboardEntry])
    def get_leaderboard(limit: int = 20):
        return cloud_store.get_leaderboard(limit=limit)

    @app.get("/api/v1/stats")
    def get_stats() -> Dict[str, Any]:
        stats = cloud_store.get_stats_summary()
        stats["serving_pod"] = pod_name
        stats["storage_backend"] = cloud_store.backend_mode
        return stats

    return app


app = create_app()
