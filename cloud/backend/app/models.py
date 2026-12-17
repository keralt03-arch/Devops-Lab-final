from __future__ import annotations

from datetime import datetime, timezone
from typing import Any, Dict, List, Optional
from pydantic import BaseModel, Field


TUNING_PRESETS: Dict[str, Dict[str, Any]] = {
    "standard": {
        "preset_name": "standard",
        "gravity_multiplier": 1.0,
        "speed_multiplier": 1.0,
        "boss_health_multiplier": 1.0,
        "boss_cadence_multiplier": 1.0,
        "server_message": "CLOUD TUNING: STANDARD DEMO",
    },
    "low_gravity_chaos": {
        "preset_name": "low_gravity_chaos",
        "gravity_multiplier": 0.58,
        "speed_multiplier": 1.18,
        "boss_health_multiplier": 1.0,
        "boss_cadence_multiplier": 1.15,
        "server_message": "CLOUD EVENT: LOW-G AERIAL CHAOS",
    },
    "hyper_speed": {
        "preset_name": "hyper_speed",
        "gravity_multiplier": 1.15,
        "speed_multiplier": 1.40,
        "boss_health_multiplier": 0.85,
        "boss_cadence_multiplier": 1.25,
        "server_message": "CLOUD EVENT: HYPER SPEEDRUN OVERDRIVE",
    },
    "boss_nightmare": {
        "preset_name": "boss_nightmare",
        "gravity_multiplier": 1.05,
        "speed_multiplier": 1.0,
        "boss_health_multiplier": 1.65,
        "boss_cadence_multiplier": 1.35,
        "server_message": "CLOUD CHALLENGE: AEGIS NIGHTMARE MODE",
    },
}


def utc_now_iso() -> str:
    return datetime.now(timezone.utc).isoformat()


class LiveTuningState(BaseModel):
    preset_name: str = "standard"
    gravity_multiplier: float = Field(default=1.0, ge=0.25, le=3.0)
    speed_multiplier: float = Field(default=1.0, ge=0.5, le=2.5)
    boss_health_multiplier: float = Field(default=1.0, ge=0.25, le=4.0)
    boss_cadence_multiplier: float = Field(default=1.0, ge=0.5, le=2.0)
    server_message: str = "CLOUD TUNING: STANDARD DEMO"
    updated_at: str = Field(default_factory=utc_now_iso)


class LiveTuningUpdate(BaseModel):
    preset_name: Optional[str] = None
    gravity_multiplier: Optional[float] = Field(default=None, ge=0.25, le=3.0)
    speed_multiplier: Optional[float] = Field(default=None, ge=0.5, le=2.5)
    boss_health_multiplier: Optional[float] = Field(default=None, ge=0.25, le=4.0)
    boss_cadence_multiplier: Optional[float] = Field(default=None, ge=0.5, le=2.0)
    server_message: Optional[str] = Field(default=None, max_length=120)


class TelemetryEventIn(BaseModel):
    run_id: str = Field(default="unknown-run", min_length=1, max_length=80)
    player_name: str = Field(default="Runner", min_length=1, max_length=48)
    event_type: str = Field(..., min_length=1, max_length=48)
    zone_or_checkpoint: str = Field(default="", max_length=80)
    split_time_sec: float = Field(default=0.0, ge=0.0, le=86400.0)
    player_speed_cms: float = Field(default=0.0, ge=0.0, le=20000.0)
    phase: int = Field(default=0, ge=0, le=10)
    boss_hp: float = Field(default=-1.0)
    cause: str = Field(default="", max_length=80)
    metadata: Dict[str, Any] = Field(default_factory=dict)


class RunSubmitIn(BaseModel):
    run_id: str = Field(..., min_length=1, max_length=80)
    player_name: str = Field(default="Runner", min_length=1, max_length=48)
    duration_sec: float = Field(..., gt=0.0, le=86400.0)
    deaths: int = Field(default=0, ge=0, le=10000)
    checkpoints_reached: int = Field(default=0, ge=0, le=100)
    boss_defeated: bool = True
    preset_name: str = Field(default="standard", max_length=48)
    client_version: str = Field(default="UE5.8-Ascension", max_length=48)
    splits: Dict[str, float] = Field(default_factory=dict)


class LeaderboardEntry(BaseModel):
    rank: int
    run_id: str
    player_name: str
    duration_sec: float
    deaths: int
    checkpoints_reached: int
    boss_defeated: bool
    preset_name: str
    client_version: str
    created_at: str


class EventRecord(BaseModel):
    id: int
    run_id: str
    player_name: str
    event_type: str
    zone_or_checkpoint: str
    split_time_sec: float
    player_speed_cms: float
    phase: int
    boss_hp: float
    cause: str
    created_at: str
