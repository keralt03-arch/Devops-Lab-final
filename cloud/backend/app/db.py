from __future__ import annotations

from contextlib import contextmanager
import json
import os
import queue
import sqlite3
import threading
from pathlib import Path
from typing import Any, Dict, List, Optional, Tuple

from .models import (
    EventRecord,
    LeaderboardEntry,
    LiveTuningState,
    LiveTuningUpdate,
    RunSubmitIn,
    TUNING_PRESETS,
    TelemetryEventIn,
    utc_now_iso,
)

try:
    import psycopg  # type: ignore
    from psycopg.rows import dict_row  # type: ignore
except ImportError:
    psycopg = None
    dict_row = None

try:
    import redis  # type: ignore
except ImportError:
    redis = None


def _default_tuning_from_env() -> LiveTuningState:
    preset = os.getenv("DEFAULT_PRESET", "standard").strip() or "standard"
    base = dict(TUNING_PRESETS.get(preset, TUNING_PRESETS["standard"]))
    if "DEFAULT_GRAVITY_MULT" in os.environ:
        base["gravity_multiplier"] = float(os.environ["DEFAULT_GRAVITY_MULT"])
    if "DEFAULT_SPEED_MULT" in os.environ:
        base["speed_multiplier"] = float(os.environ["DEFAULT_SPEED_MULT"])
    if "DEFAULT_BOSS_HP_MULT" in os.environ:
        base["boss_health_multiplier"] = float(os.environ["DEFAULT_BOSS_HP_MULT"])
    if "DEFAULT_BOSS_CADENCE_MULT" in os.environ:
        base["boss_cadence_multiplier"] = float(os.environ["DEFAULT_BOSS_CADENCE_MULT"])
    if "DEFAULT_SERVER_MSG" in os.environ and os.environ["DEFAULT_SERVER_MSG"].strip():
        base["server_message"] = os.environ["DEFAULT_SERVER_MSG"].strip()
    return LiveTuningState(**base, updated_at=utc_now_iso())


class CloudStore:
    """Thread-safe persistence store supporting PostgreSQL+Redis in K8s and SQLite locally."""

    def __init__(self, database_url: Optional[str] = None, sqlite_path: Optional[str] = None, redis_url: Optional[str] = None):
        self.database_url = (database_url if database_url is not None else os.getenv("DATABASE_URL", "")).strip()
        self.redis_url = (redis_url if redis_url is not None else os.getenv("REDIS_URL", "")).strip()

        default_sqlite = str(Path(__file__).resolve().parent.parent / "data" / "ascension_cloud.sqlite3")
        self.sqlite_path = sqlite_path or os.getenv("SQLITE_PATH", default_sqlite)

        self._lock = threading.Lock()
        self._pg_mode = bool(self.database_url.startswith(("postgres://", "postgresql://")))
        self._sqlite_conn: Optional[sqlite3.Connection] = None
        self._redis_client = None
        self._pg_pool: "queue.LifoQueue[Any]" = queue.LifoQueue(maxsize=12)

        if self._pg_mode and psycopg is None:
            raise RuntimeError("DATABASE_URL is PostgreSQL, but psycopg is not installed.")

        if not self._pg_mode:
            if self.sqlite_path != ":memory:":
                Path(self.sqlite_path).parent.mkdir(parents=True, exist_ok=True)
            self._sqlite_conn = sqlite3.connect(self.sqlite_path, check_same_thread=False)
            self._sqlite_conn.row_factory = sqlite3.Row

        if self.redis_url and redis is not None:
            try:
                self._redis_client = redis.Redis.from_url(
                    self.redis_url,
                    decode_responses=True,
                    socket_connect_timeout=1.5,
                    socket_timeout=1.5,
                )
            except Exception:
                self._redis_client = None

        self._init_schema()
        self._ensure_default_tuning()

    @property
    def backend_mode(self) -> str:
        db = "PostgreSQL" if self._pg_mode else "SQLite"
        cache = "+Redis" if self._redis_is_up() else ""
        return f"{db}{cache}"

    def _redis_is_up(self) -> bool:
        if self._redis_client is None:
            return False
        try:
            return bool(self._redis_client.ping())
        except Exception:
            return False

    @contextmanager
    def _pg_connect(self):
        conn = None
        try:
            conn = self._pg_pool.get_nowait()
            if conn.closed:
                conn = None
        except queue.Empty:
            conn = None

        if conn is None:
            conn = psycopg.connect(self.database_url, row_factory=dict_row, connect_timeout=3)

        try:
            yield conn
        except Exception:
            try:
                if not conn.closed:
                    conn.rollback()
            except Exception:
                pass
            try:
                conn.close()
            except Exception:
                pass
            raise
        else:
            if not conn.closed:
                try:
                    self._pg_pool.put_nowait(conn)
                except queue.Full:
                    conn.close()

    def _init_schema(self) -> None:
        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute(
                        """
                        CREATE TABLE IF NOT EXISTS telemetry_events (
                            id BIGSERIAL PRIMARY KEY,
                            run_id TEXT NOT NULL,
                            player_name TEXT NOT NULL,
                            event_type TEXT NOT NULL,
                            zone_or_checkpoint TEXT NOT NULL DEFAULT '',
                            split_time_sec DOUBLE PRECISION NOT NULL DEFAULT 0.0,
                            player_speed_cms DOUBLE PRECISION NOT NULL DEFAULT 0.0,
                            phase INTEGER NOT NULL DEFAULT 0,
                            boss_hp DOUBLE PRECISION NOT NULL DEFAULT -1.0,
                            cause TEXT NOT NULL DEFAULT '',
                            metadata_json TEXT NOT NULL DEFAULT '{}',
                            created_at TEXT NOT NULL
                        );
                        CREATE INDEX IF NOT EXISTS idx_events_type ON telemetry_events(event_type);
                        CREATE INDEX IF NOT EXISTS idx_events_created ON telemetry_events(id DESC);

                        CREATE TABLE IF NOT EXISTS speedrun_runs (
                            run_id TEXT PRIMARY KEY,
                            player_name TEXT NOT NULL,
                            duration_sec DOUBLE PRECISION NOT NULL,
                            deaths INTEGER NOT NULL DEFAULT 0,
                            checkpoints_reached INTEGER NOT NULL DEFAULT 0,
                            boss_defeated BOOLEAN NOT NULL DEFAULT TRUE,
                            preset_name TEXT NOT NULL DEFAULT 'standard',
                            client_version TEXT NOT NULL DEFAULT 'UE5.8-Ascension',
                            splits_json TEXT NOT NULL DEFAULT '{}',
                            created_at TEXT NOT NULL
                        );
                        CREATE INDEX IF NOT EXISTS idx_runs_duration ON speedrun_runs(duration_sec ASC);

                        CREATE TABLE IF NOT EXISTS tuning_config (
                            id INTEGER PRIMARY KEY,
                            preset_name TEXT NOT NULL,
                            gravity_multiplier DOUBLE PRECISION NOT NULL,
                            speed_multiplier DOUBLE PRECISION NOT NULL,
                            boss_health_multiplier DOUBLE PRECISION NOT NULL,
                            boss_cadence_multiplier DOUBLE PRECISION NOT NULL,
                            server_message TEXT NOT NULL,
                            updated_at TEXT NOT NULL
                        );
                        """
                    )
                conn.commit()
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                self._sqlite_conn.executescript(
                    """
                    CREATE TABLE IF NOT EXISTS telemetry_events (
                        id INTEGER PRIMARY KEY AUTOINCREMENT,
                        run_id TEXT NOT NULL,
                        player_name TEXT NOT NULL,
                        event_type TEXT NOT NULL,
                        zone_or_checkpoint TEXT NOT NULL DEFAULT '',
                        split_time_sec REAL NOT NULL DEFAULT 0.0,
                        player_speed_cms REAL NOT NULL DEFAULT 0.0,
                        phase INTEGER NOT NULL DEFAULT 0,
                        boss_hp REAL NOT NULL DEFAULT -1.0,
                        cause TEXT NOT NULL DEFAULT '',
                        metadata_json TEXT NOT NULL DEFAULT '{}',
                        created_at TEXT NOT NULL
                    );
                    CREATE INDEX IF NOT EXISTS idx_events_type ON telemetry_events(event_type);

                    CREATE TABLE IF NOT EXISTS speedrun_runs (
                        run_id TEXT PRIMARY KEY,
                        player_name TEXT NOT NULL,
                        duration_sec REAL NOT NULL,
                        deaths INTEGER NOT NULL DEFAULT 0,
                        checkpoints_reached INTEGER NOT NULL DEFAULT 0,
                        boss_defeated INTEGER NOT NULL DEFAULT 1,
                        preset_name TEXT NOT NULL DEFAULT 'standard',
                        client_version TEXT NOT NULL DEFAULT 'UE5.8-Ascension',
                        splits_json TEXT NOT NULL DEFAULT '{}',
                        created_at TEXT NOT NULL
                    );
                    CREATE INDEX IF NOT EXISTS idx_runs_duration ON speedrun_runs(duration_sec ASC);

                    CREATE TABLE IF NOT EXISTS tuning_config (
                        id INTEGER PRIMARY KEY,
                        preset_name TEXT NOT NULL,
                        gravity_multiplier REAL NOT NULL,
                        speed_multiplier REAL NOT NULL,
                        boss_health_multiplier REAL NOT NULL,
                        boss_cadence_multiplier REAL NOT NULL,
                        server_message TEXT NOT NULL,
                        updated_at TEXT NOT NULL
                    );
                    """
                )
                self._sqlite_conn.commit()

    def _ensure_default_tuning(self) -> None:
        default_state = _default_tuning_from_env()
        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute("SELECT id FROM tuning_config WHERE id = 1")
                    if cur.fetchone() is None:
                        cur.execute(
                            """
                            INSERT INTO tuning_config (
                                id, preset_name, gravity_multiplier, speed_multiplier,
                                boss_health_multiplier, boss_cadence_multiplier, server_message, updated_at
                            ) VALUES (1, %s, %s, %s, %s, %s, %s, %s)
                            ON CONFLICT (id) DO NOTHING
                            """,
                            (
                                default_state.preset_name,
                                default_state.gravity_multiplier,
                                default_state.speed_multiplier,
                                default_state.boss_health_multiplier,
                                default_state.boss_cadence_multiplier,
                                default_state.server_message,
                                default_state.updated_at,
                            ),
                        )
                conn.commit()
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                row = self._sqlite_conn.execute("SELECT id FROM tuning_config WHERE id = 1").fetchone()
                if row is None:
                    self._sqlite_conn.execute(
                        """
                        INSERT INTO tuning_config (
                            id, preset_name, gravity_multiplier, speed_multiplier,
                            boss_health_multiplier, boss_cadence_multiplier, server_message, updated_at
                        ) VALUES (1, ?, ?, ?, ?, ?, ?, ?)
                        """,
                        (
                            default_state.preset_name,
                            default_state.gravity_multiplier,
                            default_state.speed_multiplier,
                            default_state.boss_health_multiplier,
                            default_state.boss_cadence_multiplier,
                            default_state.server_message,
                            default_state.updated_at,
                        ),
                    )
                    self._sqlite_conn.commit()

    def _cache_delete(self, *keys: str) -> None:
        if self._redis_client is None:
            return
        try:
            self._redis_client.delete(*keys)
        except Exception:
            pass

    def ping(self) -> Tuple[bool, bool, str]:
        db_ok = False
        try:
            if self._pg_mode:
                with self._pg_connect() as conn:
                    with conn.cursor() as cur:
                        cur.execute("SELECT 1")
                        db_ok = True
            else:
                with self._lock:
                    assert self._sqlite_conn is not None
                    self._sqlite_conn.execute("SELECT 1").fetchone()
                    db_ok = True
        except Exception:
            db_ok = False
        redis_ok = self._redis_is_up()
        return db_ok, redis_ok, self.backend_mode

    def get_tuning(self) -> LiveTuningState:
        if self._redis_client is not None:
            try:
                cached = self._redis_client.get("ascension:tuning:v1")
                if cached:
                    return LiveTuningState(**json.loads(cached))
            except Exception:
                pass

        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute("SELECT * FROM tuning_config WHERE id = 1")
                    row = cur.fetchone()
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                row = dict(self._sqlite_conn.execute("SELECT * FROM tuning_config WHERE id = 1").fetchone())

        state = LiveTuningState(
            preset_name=row["preset_name"],
            gravity_multiplier=float(row["gravity_multiplier"]),
            speed_multiplier=float(row["speed_multiplier"]),
            boss_health_multiplier=float(row["boss_health_multiplier"]),
            boss_cadence_multiplier=float(row["boss_cadence_multiplier"]),
            server_message=row["server_message"],
            updated_at=row["updated_at"],
        )
        if self._redis_client is not None:
            try:
                self._redis_client.setex("ascension:tuning:v1", 15, state.model_dump_json())
            except Exception:
                pass
        return state

    def update_tuning(self, patch: LiveTuningUpdate) -> LiveTuningState:
        current = self.get_tuning()
        data = current.model_dump()

        if patch.preset_name and patch.preset_name in TUNING_PRESETS:
            data.update(TUNING_PRESETS[patch.preset_name])
        elif patch.preset_name:
            data["preset_name"] = patch.preset_name

        if patch.gravity_multiplier is not None:
            data["gravity_multiplier"] = patch.gravity_multiplier
            if not patch.preset_name:
                data["preset_name"] = "custom"
        if patch.speed_multiplier is not None:
            data["speed_multiplier"] = patch.speed_multiplier
            if not patch.preset_name:
                data["preset_name"] = "custom"
        if patch.boss_health_multiplier is not None:
            data["boss_health_multiplier"] = patch.boss_health_multiplier
            if not patch.preset_name:
                data["preset_name"] = "custom"
        if patch.boss_cadence_multiplier is not None:
            data["boss_cadence_multiplier"] = patch.boss_cadence_multiplier
            if not patch.preset_name:
                data["preset_name"] = "custom"
        if patch.server_message is not None:
            data["server_message"] = patch.server_message
        elif data["preset_name"] == "custom":
            data["server_message"] = "CLOUD TUNING: CUSTOM OVERRIDE"

        data["updated_at"] = utc_now_iso()
        new_state = LiveTuningState(**data)

        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute(
                        """
                        UPDATE tuning_config SET
                            preset_name=%s,
                            gravity_multiplier=%s,
                            speed_multiplier=%s,
                            boss_health_multiplier=%s,
                            boss_cadence_multiplier=%s,
                            server_message=%s,
                            updated_at=%s
                        WHERE id = 1
                        """,
                        (
                            new_state.preset_name,
                            new_state.gravity_multiplier,
                            new_state.speed_multiplier,
                            new_state.boss_health_multiplier,
                            new_state.boss_cadence_multiplier,
                            new_state.server_message,
                            new_state.updated_at,
                        ),
                    )
                conn.commit()
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                self._sqlite_conn.execute(
                    """
                    UPDATE tuning_config SET
                        preset_name=?,
                        gravity_multiplier=?,
                        speed_multiplier=?,
                        boss_health_multiplier=?,
                        boss_cadence_multiplier=?,
                        server_message=?,
                        updated_at=?
                    WHERE id = 1
                    """,
                    (
                        new_state.preset_name,
                        new_state.gravity_multiplier,
                        new_state.speed_multiplier,
                        new_state.boss_health_multiplier,
                        new_state.boss_cadence_multiplier,
                        new_state.server_message,
                        new_state.updated_at,
                    ),
                )
                self._sqlite_conn.commit()

        self._cache_delete("ascension:tuning:v1")
        return new_state

    def record_event(self, evt: TelemetryEventIn) -> EventRecord:
        now = utc_now_iso()
        meta_json = json.dumps(evt.metadata or {})
        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute(
                        """
                        INSERT INTO telemetry_events (
                            run_id, player_name, event_type, zone_or_checkpoint,
                            split_time_sec, player_speed_cms, phase, boss_hp, cause,
                            metadata_json, created_at
                        ) VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s, %s, %s)
                        RETURNING id
                        """,
                        (
                            evt.run_id,
                            evt.player_name,
                            evt.event_type,
                            evt.zone_or_checkpoint,
                            evt.split_time_sec,
                            evt.player_speed_cms,
                            evt.phase,
                            evt.boss_hp,
                            evt.cause,
                            meta_json,
                            now,
                        ),
                    )
                    new_id = int(cur.fetchone()["id"])
                conn.commit()
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                cur = self._sqlite_conn.execute(
                    """
                    INSERT INTO telemetry_events (
                        run_id, player_name, event_type, zone_or_checkpoint,
                        split_time_sec, player_speed_cms, phase, boss_hp, cause,
                        metadata_json, created_at
                    ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                    """,
                    (
                        evt.run_id,
                        evt.player_name,
                        evt.event_type,
                        evt.zone_or_checkpoint,
                        evt.split_time_sec,
                        evt.player_speed_cms,
                        evt.phase,
                        evt.boss_hp,
                        evt.cause,
                        meta_json,
                        now,
                    ),
                )
                new_id = int(cur.lastrowid)
                self._sqlite_conn.commit()

        return EventRecord(
            id=new_id,
            run_id=evt.run_id,
            player_name=evt.player_name,
            event_type=evt.event_type,
            zone_or_checkpoint=evt.zone_or_checkpoint,
            split_time_sec=evt.split_time_sec,
            player_speed_cms=evt.player_speed_cms,
            phase=evt.phase,
            boss_hp=evt.boss_hp,
            cause=evt.cause,
            created_at=now,
        )

    def submit_run(self, run: RunSubmitIn) -> LeaderboardEntry:
        now = utc_now_iso()
        splits_json = json.dumps(run.splits or {})
        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute(
                        """
                        INSERT INTO speedrun_runs (
                            run_id, player_name, duration_sec, deaths, checkpoints_reached,
                            boss_defeated, preset_name, client_version, splits_json, created_at
                        ) VALUES (%s, %s, %s, %s, %s, %s, %s, %s, %s, %s)
                        ON CONFLICT (run_id) DO UPDATE SET
                            player_name = EXCLUDED.player_name,
                            duration_sec = EXCLUDED.duration_sec,
                            deaths = EXCLUDED.deaths,
                            checkpoints_reached = EXCLUDED.checkpoints_reached,
                            boss_defeated = EXCLUDED.boss_defeated,
                            preset_name = EXCLUDED.preset_name,
                            client_version = EXCLUDED.client_version,
                            splits_json = EXCLUDED.splits_json,
                            created_at = EXCLUDED.created_at
                        """,
                        (
                            run.run_id,
                            run.player_name,
                            run.duration_sec,
                            run.deaths,
                            run.checkpoints_reached,
                            run.boss_defeated,
                            run.preset_name,
                            run.client_version,
                            splits_json,
                            now,
                        ),
                    )
                conn.commit()
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                self._sqlite_conn.execute(
                    """
                    INSERT OR REPLACE INTO speedrun_runs (
                        run_id, player_name, duration_sec, deaths, checkpoints_reached,
                        boss_defeated, preset_name, client_version, splits_json, created_at
                    ) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
                    """,
                    (
                        run.run_id,
                        run.player_name,
                        run.duration_sec,
                        run.deaths,
                        run.checkpoints_reached,
                        1 if run.boss_defeated else 0,
                        run.preset_name,
                        run.client_version,
                        splits_json,
                        now,
                    ),
                )
                self._sqlite_conn.commit()

        self._cache_delete("ascension:leaderboard:top20")
        board = self.get_leaderboard(limit=50)
        for item in board:
            if item.run_id == run.run_id:
                return item
        return LeaderboardEntry(
            rank=1,
            run_id=run.run_id,
            player_name=run.player_name,
            duration_sec=run.duration_sec,
            deaths=run.deaths,
            checkpoints_reached=run.checkpoints_reached,
            boss_defeated=run.boss_defeated,
            preset_name=run.preset_name,
            client_version=run.client_version,
            created_at=now,
        )

    def get_leaderboard(self, limit: int = 20) -> List[LeaderboardEntry]:
        safe_limit = max(1, min(100, int(limit)))
        if safe_limit <= 20 and self._redis_client is not None:
            try:
                cached = self._redis_client.get("ascension:leaderboard:top20")
                if cached:
                    items = [LeaderboardEntry(**x) for x in json.loads(cached)]
                    return items[:safe_limit]
            except Exception:
                pass

        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute(
                        """
                        SELECT run_id, player_name, duration_sec, deaths, checkpoints_reached,
                               boss_defeated, preset_name, client_version, created_at
                        FROM speedrun_runs
                        WHERE boss_defeated = TRUE
                        ORDER BY duration_sec ASC, deaths ASC
                        LIMIT %s
                        """,
                        (safe_limit,),
                    )
                    rows = cur.fetchall()
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                rows = [
                    dict(r)
                    for r in self._sqlite_conn.execute(
                        """
                        SELECT run_id, player_name, duration_sec, deaths, checkpoints_reached,
                               boss_defeated, preset_name, client_version, created_at
                        FROM speedrun_runs
                        WHERE boss_defeated = 1
                        ORDER BY duration_sec ASC, deaths ASC
                        LIMIT ?
                        """,
                        (safe_limit,),
                    ).fetchall()
                ]

        entries = [
            LeaderboardEntry(
                rank=idx + 1,
                run_id=r["run_id"],
                player_name=r["player_name"],
                duration_sec=round(float(r["duration_sec"]), 3),
                deaths=int(r["deaths"]),
                checkpoints_reached=int(r["checkpoints_reached"]),
                boss_defeated=bool(r["boss_defeated"]),
                preset_name=r["preset_name"],
                client_version=r["client_version"],
                created_at=r["created_at"],
            )
            for idx, r in enumerate(rows)
        ]

        if safe_limit == 20 and self._redis_client is not None:
            try:
                self._redis_client.setex(
                    "ascension:leaderboard:top20",
                    15,
                    json.dumps([e.model_dump() for e in entries]),
                )
            except Exception:
                pass
        return entries

    def get_recent_events(self, limit: int = 25) -> List[EventRecord]:
        safe_limit = max(1, min(100, int(limit)))
        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute(
                        """
                        SELECT id, run_id, player_name, event_type, zone_or_checkpoint,
                               split_time_sec, player_speed_cms, phase, boss_hp, cause, created_at
                        FROM telemetry_events
                        ORDER BY id DESC
                        LIMIT %s
                        """,
                        (safe_limit,),
                    )
                    rows = cur.fetchall()
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                rows = [
                    dict(r)
                    for r in self._sqlite_conn.execute(
                        """
                        SELECT id, run_id, player_name, event_type, zone_or_checkpoint,
                               split_time_sec, player_speed_cms, phase, boss_hp, cause, created_at
                        FROM telemetry_events
                        ORDER BY id DESC
                        LIMIT ?
                        """,
                        (safe_limit,),
                    ).fetchall()
                ]
        return [
            EventRecord(
                id=int(r["id"]),
                run_id=r["run_id"],
                player_name=r["player_name"],
                event_type=r["event_type"],
                zone_or_checkpoint=r["zone_or_checkpoint"],
                split_time_sec=round(float(r["split_time_sec"]), 3),
                player_speed_cms=round(float(r["player_speed_cms"]), 1),
                phase=int(r["phase"]),
                boss_hp=float(r["boss_hp"]),
                cause=r["cause"],
                created_at=r["created_at"],
            )
            for r in rows
        ]

    def get_stats_summary(self) -> Dict[str, Any]:
        if self._pg_mode:
            with self._pg_connect() as conn:
                with conn.cursor() as cur:
                    cur.execute("SELECT COUNT(*) AS cnt, MIN(duration_sec) AS best, AVG(duration_sec) AS avg_dur FROM speedrun_runs WHERE boss_defeated = TRUE")
                    run_row = cur.fetchone()
                    cur.execute("SELECT COUNT(*) AS cnt FROM telemetry_events")
                    evt_cnt = int(cur.fetchone()["cnt"])
                    cur.execute("SELECT COUNT(*) AS cnt FROM telemetry_events WHERE event_type = 'player_died'")
                    death_cnt = int(cur.fetchone()["cnt"])
                    cur.execute(
                        """
                        SELECT zone_or_checkpoint AS label, COUNT(*) AS hits, AVG(split_time_sec) AS avg_split
                        FROM telemetry_events
                        WHERE event_type = 'checkpoint_reached' AND zone_or_checkpoint <> ''
                        GROUP BY zone_or_checkpoint
                        ORDER BY avg_split ASC
                        """
                    )
                    funnel = [
                        {
                            "checkpoint": r["label"],
                            "hits": int(r["hits"]),
                            "avg_split_sec": round(float(r["avg_split"] or 0.0), 2),
                        }
                        for r in cur.fetchall()
                    ]
        else:
            with self._lock:
                assert self._sqlite_conn is not None
                run_row = dict(
                    self._sqlite_conn.execute(
                        "SELECT COUNT(*) AS cnt, MIN(duration_sec) AS best, AVG(duration_sec) AS avg_dur FROM speedrun_runs WHERE boss_defeated = 1"
                    ).fetchone()
                )
                evt_cnt = int(self._sqlite_conn.execute("SELECT COUNT(*) AS cnt FROM telemetry_events").fetchone()["cnt"])
                death_cnt = int(
                    self._sqlite_conn.execute(
                        "SELECT COUNT(*) AS cnt FROM telemetry_events WHERE event_type = 'player_died'"
                    ).fetchone()["cnt"]
                )
                funnel = [
                    {
                        "checkpoint": r["label"],
                        "hits": int(r["hits"]),
                        "avg_split_sec": round(float(r["avg_split"] or 0.0), 2),
                    }
                    for r in self._sqlite_conn.execute(
                        """
                        SELECT zone_or_checkpoint AS label, COUNT(*) AS hits, AVG(split_time_sec) AS avg_split
                        FROM telemetry_events
                        WHERE event_type = 'checkpoint_reached' AND zone_or_checkpoint <> ''
                        GROUP BY zone_or_checkpoint
                        ORDER BY avg_split ASC
                        """
                    ).fetchall()
                ]

        return {
            "total_completed_runs": int(run_row["cnt"] or 0),
            "best_clear_time_sec": round(float(run_row["best"]), 3) if run_row["best"] is not None else None,
            "avg_clear_time_sec": round(float(run_row["avg_dur"]), 3) if run_row["avg_dur"] is not None else None,
            "total_events": evt_cnt,
            "total_deaths": death_cnt,
            "checkpoint_funnel": funnel,
        }
