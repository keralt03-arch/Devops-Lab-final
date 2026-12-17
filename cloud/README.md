# Ascension Cloud — DevOps & Kubernetes Architecture

Cloud microservice backend, Web Dashboard, Kubernetes manifests, Helm chart, Prometheus + Grafana observability, k6 load testing, and GitHub Actions CI/CD wired directly into Unreal Engine 5.8 (`UAscensionCloudSubsystem`).

## Architecture Overview

1. **Unreal Engine 5.8 Client (`Source/Ascension/AscensionCloudSubsystem.*`)**
   - Polls live gameplay tuning (`GET /api/v1/tuning`) at run start / respawn / `Ascension.RefreshTuning`.
   - Applies live cloud multipliers safely to `UParkourMovementComponent` (gravity & movement speed) and `AAscensionBossBase` (HP & attack cadence).
   - Streams checkpoint splits, player deaths, boss Phase 2 transitions (`POST /api/v1/events`), and completed speedruns (`POST /api/v1/runs`) asynchronously with zero frame stutter and graceful offline fallback.

2. **Microservice API & Dashboard (`cloud/backend/`)**
   - **FastAPI** service exposing REST endpoints, **Prometheus `/metrics`**, Kubernetes probes (`/healthz`, `/readyz`), and a live **Web Leaderboard & Tuning Dashboard** at `/`.
   - **PostgreSQL 16 + Redis 7** persistence/caching in Docker Compose & Kubernetes, with automatic **SQLite** fallback for instant local runs.

3. **Containerization, Kubernetes & Observability (`cloud/k8s/`, `cloud/helm/`)**
   - `Namespace` (`ascension-cloud`), `ConfigMap`, `Secret`, PostgreSQL `StatefulSet` + `PVC`, Redis `Deployment`, 2-replica FastAPI `Deployment`, `NodePort` (`30080`), `HorizontalPodAutoscaler` (`2 -> 8` pods on CPU utilization), `Ingress`, `Prometheus` (`30090`), and `Grafana` (`30300`), plus packaged Helm chart (`cloud/helm/ascension-cloud/`).

4. **CI/CD & Load Testing (`cloud/ci/cloud-ci-cd.yml`, `cloud/loadtest/`)**
   - GitHub Actions runs `pytest`, lints/templates the Helm chart, and pushes container images to `ghcr.io`.
   - `k6` simulates concurrent Unreal clients to demonstrate Kubernetes **HPA autoscaling** live.

## Quick Start

### Immediate Local Mode (Works without Docker/K8s)
```powershell
powershell -ExecutionPolicy Bypass -File cloud\scripts\Start-LocalCloud.ps1
```
Open http://127.0.0.1:30080 in your browser and hit Play in Unreal Engine 5.8.

### Full Docker + Kind Kubernetes Deployment (One-Time Setup)
1. **Run once in an Administrator PowerShell** (enables WSL2/VirtualMachinePlatform, installs Docker Desktop, repairs PATH `kubectl`), then reboot when prompted:
   ```powershell
   powershell -ExecutionPolicy Bypass -File cloud\scripts\Setup-DockerAndK8s.ps1
   ```
2. After rebooting and starting **Docker Desktop**, deploy the full Kubernetes cluster:
   ```powershell
   powershell -ExecutionPolicy Bypass -File cloud\scripts\Deploy-AscensionK8s.ps1
   ```
3. Run the load test to watch Kubernetes HPA scale `ascension-api` from `2` to `8` pods:
   ```powershell
   powershell -ExecutionPolicy Bypass -File cloud\scripts\Run-LoadTest.ps1
   ```
