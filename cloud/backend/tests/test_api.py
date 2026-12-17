from pathlib import Path
from fastapi.testclient import TestClient

from app.db import CloudStore
from app.main import create_app


def _make_client(tmp_path: Path) -> TestClient:
    store = CloudStore(database_url="", sqlite_path=str(tmp_path / "test.sqlite3"), redis_url="")
    return TestClient(create_app(store=store))


def test_health_and_readiness(tmp_path: Path):
    client = _make_client(tmp_path)
    r = client.get("/healthz")
    assert r.status_code == 200
    assert r.json()["status"] == "ok"

    ready = client.get("/readyz")
    assert ready.status_code == 200
    assert ready.json()["database_ok"] is True


def test_live_tuning_presets_and_custom_override(tmp_path: Path):
    client = _make_client(tmp_path)

    initial = client.get("/api/v1/tuning")
    assert initial.status_code == 200
    assert initial.json()["preset_name"] == "standard"
    assert initial.json()["gravity_multiplier"] == 1.0

    low_g = client.put("/api/v1/tuning", json={"preset_name": "low_gravity_chaos"})
    assert low_g.status_code == 200
    data = low_g.json()
    assert data["preset_name"] == "low_gravity_chaos"
    assert data["gravity_multiplier"] < 1.0
    assert data["speed_multiplier"] > 1.0

    custom = client.put("/api/v1/tuning", json={"boss_health_multiplier": 1.85})
    assert custom.status_code == 200
    assert custom.json()["preset_name"] == "custom"
    assert custom.json()["boss_health_multiplier"] == 1.85


def test_telemetry_events_runs_leaderboard_and_prometheus(tmp_path: Path):
    client = _make_client(tmp_path)

    ev1 = client.post(
        "/api/v1/events",
        json={
            "run_id": "run-101",
            "player_name": "RunnerA",
            "event_type": "checkpoint_reached",
            "zone_or_checkpoint": "DEMO_CKPT_Z2_Canyon",
            "split_time_sec": 18.4,
            "player_speed_cms": 1350.0,
        },
    )
    assert ev1.status_code == 201

    ev2 = client.post(
        "/api/v1/events",
        json={
            "run_id": "run-101",
            "player_name": "RunnerA",
            "event_type": "player_died",
            "cause": "BossBeam",
            "split_time_sec": 62.0,
        },
    )
    assert ev2.status_code == 201

    slow_run = client.post(
        "/api/v1/runs",
        json={
            "run_id": "run-100",
            "player_name": "RunnerSlow",
            "duration_sec": 132.5,
            "deaths": 2,
            "checkpoints_reached": 4,
            "boss_defeated": True,
            "preset_name": "standard",
        },
    )
    assert slow_run.status_code == 201

    fast_run = client.post(
        "/api/v1/runs",
        json={
            "run_id": "run-101",
            "player_name": "RunnerFast",
            "duration_sec": 88.25,
            "deaths": 1,
            "checkpoints_reached": 4,
            "boss_defeated": True,
            "preset_name": "standard",
        },
    )
    assert fast_run.status_code == 201

    lb = client.get("/api/v1/leaderboard")
    assert lb.status_code == 200
    rows = lb.json()
    assert len(rows) == 2
    assert rows[0]["player_name"] == "RunnerFast"
    assert rows[0]["rank"] == 1
    assert rows[1]["rank"] == 2

    stats = client.get("/api/v1/stats").json()
    assert stats["total_completed_runs"] == 2
    assert stats["best_clear_time_sec"] == 88.25
    assert stats["total_deaths"] == 1
    assert stats["total_events"] == 2

    metrics = client.get("/metrics")
    assert metrics.status_code == 200
    assert "ascension_http_requests_total" in metrics.text
    assert "ascension_runs_completed_total" in metrics.text

    dash = client.get("/")
    assert dash.status_code == 200
    assert "ASCENSION" in dash.text
