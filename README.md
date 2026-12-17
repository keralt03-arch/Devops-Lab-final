# Ascension — Cloud-Native DevOps & Unreal Engine 5.8 FYP

First-person parkour movement and boss combat vertical slice built with **Unreal Engine 5.8 (C++20)**, integrated with a containerized **Docker + Kubernetes** cloud telemetry, speedrun leaderboard, live-tuning, observability, and CI/CD platform.

## DevOps Tools & Stack Used
- **Game Client:** Unreal Engine 5.8 (C++20, `UAscensionCloudSubsystem` async `HTTP` / `Json` telemetry & tuning client)
- **Containerization:** Docker (multi-layer non-root `python:3.12-slim` image with healthcheck) & Docker Compose (`cloud/docker-compose.yml`)
- **Orchestration & Packaging:** Kubernetes (`Kind`, `Namespace`, `Deployment`, `StatefulSet`, `PersistentVolumeClaim`, `Service`/`NodePort`, `Ingress`, `ConfigMap`, `Secret`, `HorizontalPodAutoscaler` `2 -> 8` pods, `metrics-server`) & **Helm v3** chart (`cloud/helm/ascension-cloud/`)
- **Backend & Data Layer:** FastAPI + Uvicorn, PostgreSQL 16 (with connection pooling), Redis 7 cache (with SQLite local fallback)
- **Observability & Load Testing:** Prometheus (`/metrics`), Grafana (auto-provisioned telemetry & latency dashboard), and Grafana `k6` load testing (`450+ req/s`, `p(95) ~18 ms`)
- **CI/CD:** GitHub Actions (`cloud/ci/cloud-ci-cd.yml`) running automated `pytest`, `helm lint` / `helm template`, and Docker Buildx publishing to GitHub Container Registry (`ghcr.io`)

## Key Benefits
- **Elastic Scalability & High Availability:** Kubernetes `HorizontalPodAutoscaler` automatically scales API replicas (`2 -> 8` pods) during concurrent player traffic spikes with zero downtime.
- **Live Cloud Game Tuning (Zero Recompile):** Designers and operators can adjust gravity, parkour speed, boss HP, and boss attack cadence live from the cloud dashboard or API without rebuilding or redistributing Unreal C++ binaries.
- **Low-Latency & Fault-Tolerant Gameplay:** Redis caching + pooled PostgreSQL keep `p(95)` API latency under `20 ms`, while non-blocking async UE5 HTTP requests fall back gracefully to local defaults if offline.
- **End-to-End Observability & Reproducible Delivery:** Real-time Prometheus and Grafana metrics track gameplay funnels and cluster health, backed by declarative IaC (Kubernetes YAML + Helm) and automated GitHub Actions CI/CD.

## Unreal Engine 5.8 Features
- **Parkour Movement (`UParkourMovementComponent`):** Sprinting, crouching/sliding with slope acceleration/deceleration and momentum carry, wall-running, wall-climbing with automatic ledge vaulting/mantling, double-jumping, and dynamic moving-target grapple hooks.
- **Data-Driven Weapons (`UWeaponConfigDataAsset`, `AWeaponBase`, `UWeaponSwapComponent`):** Animated weapon pickup & throw physics, procedural kickback/reload, and recoil-boost shotgun jumping (`DA_AssaultRifle`, `DA_BoostShotgun`).
- **Combat & HUD (`UCombatTargetComponent`, `AAscensionHUD`):** Armor vs. weak-point hit zones (`0.1x` deflected / `2.0x` flank / `2.5x` top core), floating `BP_SkyDrone` targets, grapple -> melee bounce-up combos, player HP/vignette, hitmarkers, boss health/phase bar, and live cloud status pill.
- **Boss & Playable Demo Loop (`AAscensionBossBase`, `ACheckpointTriggerVolume`):** Continuous 5-zone Gauntlet and Grand Boss Arena with `IntroReveal` cutscene in `/Game/FirstPerson/Lvl_FirstPerson`.

## Quick Start

### 1. Clone the Repository
```bash
git clone https://github.com/keralt03-arch/Devops-Lab-final.git
cd Devops-Lab-final
```

### 2. Deploy the Docker + Kubernetes Stack (Kind)
1. Ensure Docker Desktop (WSL2) is running.
2. Deploy PostgreSQL, Redis, FastAPI (`2 -> 8` HPA), `metrics-server`, Prometheus, Grafana, and Ingress:
   ```powershell
   powershell -ExecutionPolicy Bypass -File cloud\scripts\Deploy-AscensionK8s.ps1
   ```
3. Open the live services:
   - **Web Dashboard & UE Endpoint:** http://127.0.0.1:30080
   - **Prometheus UI:** http://127.0.0.1:30090
   - **Grafana UI (`admin` / `ascension`):** http://127.0.0.1:30300
4. Run the `k6` load test to watch HPA pod autoscaling (`kubectl get hpa,pods -n ascension-cloud -w`):
   ```powershell
   powershell -ExecutionPolicy Bypass -File cloud\scripts\Run-LoadTest.ps1
   ```

### 3. Build & Play Unreal Engine 5.8
1. Install **Unreal Engine 5.8**.
2. Right-click `Ascension.uproject` and choose **Generate Visual Studio project files** (or build from PowerShell):
   ```powershell
   & "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" AscensionEditor Win64 Development "$PWD\Ascension.uproject" -WaitMutex
   ```
3. Open `Ascension.uproject` in Unreal Engine 5.8 and press **Play** in `/Game/FirstPerson/Lvl_FirstPerson`.

## Controls
- **Move:** `WASD`
- **Sprint:** `Left Shift`
- **Jump / Double Jump / Wall Jump / Cancel Grapple:** `Space`
- **Crouch / Slide (hold while grappling + meleeing to suppress bounce):** `Left Ctrl`
- **Grapple Hook:** `Mouse Button 4`
- **Fire:** `Left Mouse Button`
- **Reload / Instant Respawn or Demo Replay:** `R`
- **Pick Up Weapon:** `E`
- **Throw Weapon:** `G`
- **Quick Melee / Grapple-Melee Boost:** `V` or `Middle Mouse Button`
