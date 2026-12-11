# Ascension

First-person parkour movement and combat vertical slice built with **Unreal Engine 5.8 (C++20)**.

## Features
- **Parkour Movement (`UParkourMovementComponent`):** Sprinting, crouching/sliding with slope acceleration/deceleration and momentum carry, wall-running, wall-climbing with automatic ledge vaulting/mantling, double-jumping, and dynamic moving-target grapple hooks.
- **Data-Driven Weapons (`UWeaponConfigDataAsset`, `AWeaponBase`, `UWeaponSwapComponent`):** Animated weapon pickup & throw physics, procedural kickback/reload, and recoil-boost shotgun jumping (`DA_AssaultRifle`, `DA_BoostShotgun`).
- **Combat & HUD (`UCombatTargetComponent`, `AAscensionHUD`):** Armor vs. weak-point hit zones (`0.1x` deflected / `2.0x` flank / `2.5x` top core), floating `BP_SkyDrone` targets, grapple -> melee bounce-up combos, player HP/vignette, hitmarkers, and boss health/phase bar.
- **Boss & Playable Demo Loop (`AAscensionBossBase`, `ACheckpointTriggerVolume`):** Continuous Part A Entry Gauntlet into Part B Multi-Ring Arena in `/Game/FirstPerson/Lvl_FirstPerson`.

## Getting Started (For Collaborators)
1. Install **Unreal Engine 5.8**.
2. Clone the repository:
   ```bash
   git clone https://github.com/keralt03-arch/Ascension.git
   ```
3. Right-click `Ascension.uproject` and choose **Generate Visual Studio project files** (or build directly from the command line):
   ```powershell
   & "C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" AscensionEditor Win64 Development "$PWD\Ascension.uproject" -WaitMutex
   ```
4. Open `Ascension.uproject` in Unreal Engine 5.8 and press **Play** in `/Game/FirstPerson/Lvl_FirstPerson`.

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
