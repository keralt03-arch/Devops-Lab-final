"""
Builds Ascension's Phase 7 Grand 10-Zone Tutorial-First Demo Course in /Game/FirstPerson/Lvl_FirstPerson:
  -Zone 01: Awakening Hall & Sprint/Jump/Double-Jump Runway (Checkpoint #0)
  -Zone 02: High-Speed Slide Conduit (Downhill Slope + 3 Slide Gates + Slide-Jump Gap)
  -Zone 03: Chained Wall-Run Canyon (Checkpoint #1, 6 L/R Panels + Speedrunner Grapple Line)
  -Zone 04: Vertical Ascent Shaft (Checkpoint #2, 4 Chained Wall-Climb & Mantle Tiers)
  -Zone 05: Grapple Transit Bay (Checkpoint #3, 5 Sequenced Orange Grapple Anchors)
  -Zone 06: Armory, Firing Range & Weapon Mechanics (Checkpoint #4, Lanes A/B/C)
  -Zone 07: Recoil-Boost Launch Tower (Checkpoint #5, Slide-Blast + Vertical Chimneys + Alt Climb Route)
  -Zone 08: Katana Dojo Bridge (Checkpoint #6, Close-Range Combo + Aerial Bounce Drones)
  -Zone 09: Grand Aerial Drone Hangar (Checkpoint #7, 8 Hover/Patrol Drones + Wall-Runs + Grapples)
  -Zone 10: Pre-Boss Threshold (Checkpoint #8) & Colossal Vertical Boss Arena (R=2850 cm, BP_DemoBoss)
"""

import math
import unreal

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
eal = unreal.EditorAssetLibrary

# Load sculpted modular meshes
SM_FLOOR = unreal.load_asset("/Game/FirstPerson/Meshes/SM_FacilityFloorTile")
SM_WALLRUN = unreal.load_asset("/Game/FirstPerson/Meshes/SM_WallRunPanel")
SM_CLIMB = unreal.load_asset("/Game/FirstPerson/Meshes/SM_WallClimbPanel")
SM_SLIDE_ARCH = unreal.load_asset("/Game/FirstPerson/Meshes/SM_SlideGateArch")
SM_GRAPPLE = unreal.load_asset("/Game/FirstPerson/Meshes/SM_GrappleAnchorNode")
SM_PILLAR = unreal.load_asset("/Game/FirstPerson/Meshes/SM_CoverPillar")
SM_RAIL = unreal.load_asset("/Game/FirstPerson/Meshes/SM_CatwalkRail")
SM_TRUSS = unreal.load_asset("/Game/FirstPerson/Meshes/SM_OverheadTruss")
SM_PIPE = unreal.load_asset("/Game/FirstPerson/Meshes/SM_PipeCluster")
SM_DOOR = unreal.load_asset("/Game/FirstPerson/Meshes/SM_DoorwayFrame")
SM_CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")

MI_GUNMETAL = unreal.load_asset("/Game/FirstPerson/Materials/MI_BrushedGunmetal")
MI_CARBON = unreal.load_asset("/Game/FirstPerson/Materials/MI_MatteCarbon")
MI_TITANIUM = unreal.load_asset("/Game/FirstPerson/Materials/MI_WornTitanium")

DA_AR = unreal.load_asset("/Game/FirstPerson/Weapons/DA_AssaultRifle")
DA_SG = unreal.load_asset("/Game/FirstPerson/Weapons/DA_BoostShotgun")

BP_DRONE = unreal.load_asset("/Game/FirstPerson/Blueprints/BP_SkyDrone")
BP_BOSS = unreal.load_asset("/Game/FirstPerson/Blueprints/BP_DemoBoss")
DRONE_CLS = BP_DRONE.generated_class() if BP_DRONE else unreal.SkyDroneEnemy
BOSS_CLS = BP_BOSS.generated_class() if BP_BOSS else unreal.AscensionBossBase

NS_DUST_MOTES = unreal.load_asset("/Game/FirstPerson/VFX/NS_FacilityDustMotes")
NS_STEAM_JET = unreal.load_asset("/Game/FirstPerson/VFX/NS_SteamJet")
NS_CONDUIT_SPARKS = unreal.load_asset("/Game/FirstPerson/VFX/NS_ConduitSparks")
NS_CKPT_BURST = unreal.load_asset("/Game/FirstPerson/VFX/NS_CheckpointBurst")

SFX_CKPT = unreal.load_asset("/Game/FirstPerson/Audio/SFX_CheckpointChime")
SFX_TUT_PING = unreal.load_asset("/Game/FirstPerson/Audio/SFX_TutorialPing")


def clear_previous_demo_actors():
    removed = 0
    for act in list(eas.get_all_level_actors()):
        if act is None:
            continue
        lbl = act.get_actor_label()
        if lbl.startswith("DEMO_") or "AscensionDemoCourse" in [str(t) for t in act.tags]:
            eas.destroy_actor(act)
            removed += 1
    print(f"[Level] Cleared {removed} previous DEMO_ actors")


def tag_demo(act, label: str, folder: str):
    if act is None:
        return None
    act.set_actor_label(label)
    act.set_folder_path(f"AscensionDemo/{folder}")
    tags = list(act.tags)
    if unreal.Name("AscensionDemoCourse") not in tags:
        tags.append(unreal.Name("AscensionDemoCourse"))
    act.tags = tags
    return act


def spawn_mesh(label: str, folder: str, sm, loc, rot=(0.0, 0.0, 0.0), scale=(1.0, 1.0, 1.0), extra_tags=None, mat_override=None, no_collision=False):
    act = eas.spawn_actor_from_class(
        unreal.StaticMeshActor,
        unreal.Vector(loc[0], loc[1], loc[2]),
        unreal.Rotator(rot[0], rot[1], rot[2]),
    )
    if act is None:
        return None
    act.set_actor_scale3d(unreal.Vector(scale[0], scale[1], scale[2]))
    smc = act.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.MOVABLE)
    if sm is not None:
        smc.set_static_mesh(sm)
    if mat_override is not None:
        smc.set_material(0, mat_override)
    smc.set_editor_property("affect_dynamic_indirect_lighting", False)
    if no_collision:
        smc.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    tag_demo(act, label, folder)
    if extra_tags:
        t_list = list(act.tags)
        c_list = list(smc.component_tags)
        for et in extra_tags:
            nm = unreal.Name(et)
            if nm not in t_list:
                t_list.append(nm)
            if nm not in c_list:
                c_list.append(nm)
        act.tags = t_list
        smc.component_tags = c_list
    return act


def build_deck(prefix: str, folder: str, x_start: float, x_end: float, y_half_width: float, z_top: float, with_rails: bool = False):
    """Lays a clean seamless walkable deck from x_start to x_end with top surface at z_top."""
    length = max(200.0, x_end - x_start)
    width = max(200.0, y_half_width * 2.0)
    # Solid structural under-slab so high-speed sweeps can never slip through tile seams
    spawn_mesh(
        f"{prefix}_SubDeck",
        folder,
        SM_CUBE,
        ((x_start + x_end) * 0.5, 0.0, z_top - 26.0),
        scale=(length / 100.0, width / 100.0, 0.20),
        mat_override=MI_CARBON,
    )
    nx = max(1, round(length / 400.0))
    ny = max(1, round(width / 400.0))
    dx = length / nx
    dy = width / ny
    for ix in range(nx):
        cx = x_start + (ix + 0.5) * dx
        for iy in range(ny):
            cy = -y_half_width + (iy + 0.5) * dy
            spawn_mesh(
                f"{prefix}_Tile_{ix}_{iy}",
                folder,
                SM_FLOOR,
                (cx, cy, z_top),
                scale=(dx / 400.0, dy / 400.0, 1.0),
            )
    if with_rails:
        for ix in range(nx):
            cx = x_start + (ix + 0.5) * dx
            spawn_mesh(f"{prefix}_RailL_{ix}", folder, SM_RAIL, (cx, -y_half_width + 10.0, z_top), scale=(dx / 400.0, 1.0, 1.0))
            spawn_mesh(f"{prefix}_RailR_{ix}", folder, SM_RAIL, (cx, y_half_width - 10.0, z_top), scale=(dx / 400.0, 1.0, 1.0))


def spawn_grapple_node(label: str, folder: str, loc, scale: float = 1.35):
    return spawn_mesh(
        label,
        folder,
        SM_GRAPPLE,
        loc,
        scale=(scale, scale, scale),
        extra_tags=["GrapplePoint"],
    )


def spawn_checkpoint(label: str, folder: str, loc, extent, toast_text: str, yaw: float = 0.0, boss_actor=None, is_pit_reset: bool = False):
    act = eas.spawn_actor_from_class(
        unreal.CheckpointTriggerVolume,
        unreal.Vector(loc[0], loc[1], loc[2]),
        unreal.Rotator(0.0, yaw, 0.0),
    )
    tag_demo(act, label, folder)
    tbox = act.get_editor_property("trigger_box")
    if tbox:
        tbox.set_box_extent(unreal.Vector(extent[0], extent[1], extent[2]))
    r_pt = act.get_editor_property("respawn_point")
    if r_pt:
        r_pt.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, -extent[2] + 98.0))
    if is_pit_reset:
        act.set_editor_property("respawn_on_overlap", True)
        act.set_editor_property("show_hud_confirmation", False)
    elif boss_actor is not None:
        act.set_editor_property("trigger_boss_encounter", True)
        act.set_editor_property("boss_to_activate", boss_actor)
        act.set_editor_property("show_hud_confirmation", False)
    else:
        act.set_editor_property("show_hud_confirmation", bool(toast_text))
        if toast_text:
            act.set_editor_property("checkpoint_confirmation_text", unreal.Text(toast_text))
        if NS_CKPT_BURST:
            act.set_editor_property("activation_burst_vfx", NS_CKPT_BURST)
        if SFX_CKPT:
            act.set_editor_property("activation_chime_sfx", SFX_CKPT)
    return act


def spawn_tutorial(label: str, folder: str, loc, extent, tut_id: str, keycap: str, title: str, sub: str, zone_toast: str = ""):
    act = eas.spawn_actor_from_class(
        unreal.TutorialPromptVolume,
        unreal.Vector(loc[0], loc[1], loc[2]),
        unreal.Rotator(0.0, 0.0, 0.0),
    )
    tag_demo(act, label, folder)
    tbox = act.get_editor_property("trigger_box")
    if tbox:
        tbox.set_box_extent(unreal.Vector(extent[0], extent[1], extent[2]))
    act.set_editor_property("tutorial_id", unreal.Name(tut_id))
    act.set_editor_property("keycap_text", unreal.Text(keycap))
    act.set_editor_property("action_title", unreal.Text(title))
    act.set_editor_property("sub_text", unreal.Text(sub))
    if zone_toast:
        act.set_editor_property("zone_toast_text", unreal.Text(zone_toast))
    if SFX_TUT_PING:
        act.set_editor_property("prompt_ping_sfx", SFX_TUT_PING)
        act.set_editor_property("prompt_complete_sfx", SFX_TUT_PING)
    return act


def spawn_weapon_pickup(label: str, folder: str, loc, da, pedestal: bool = True):
    if pedestal:
        spawn_mesh(f"{label}_Pedestal", folder, SM_CUBE, (loc[0], loc[1], loc[2] - 45.0), scale=(0.65, 0.65, 0.85), mat_override=MI_TITANIUM)
    w = eas.spawn_actor_from_class(
        unreal.WeaponBase,
        unreal.Vector(loc[0], loc[1], loc[2] + 18.0),
        unreal.Rotator(0.0, 25.0, 0.0),
    )
    tag_demo(w, label, folder)
    if da:
        w.set_weapon_config(da, True)
    return w


def spawn_drone(label: str, folder: str, loc, patrol: bool = False, patrol_offset=(0.0, 480.0, 0.0), patrol_speed: float = 1.35, phase: float = 0.0):
    d = eas.spawn_actor_from_class(
        DRONE_CLS,
        unreal.Vector(loc[0], loc[1], loc[2]),
        unreal.Rotator(0.0, 180.0, 0.0),
    )
    tag_demo(d, label, folder)
    d.set_editor_property("auto_respawn", True)
    d.set_editor_property("respawn_delay", 3.5)
    d.set_editor_property("hover_phase_offset", phase)
    d.set_editor_property("enable_patrol", patrol)
    if patrol:
        d.set_editor_property("patrol_offset", unreal.Vector(patrol_offset[0], patrol_offset[1], patrol_offset[2]))
        d.set_editor_property("patrol_speed", patrol_speed)
    return d


def spawn_light(label: str, folder: str, loc, color=(0.75, 0.90, 1.0), intensity: float = 3800.0, radius: float = 1650.0):
    lt = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(loc[0], loc[1], loc[2]), unreal.Rotator())
    tag_demo(lt, label, folder)
    plc = lt.point_light_component
    plc.set_mobility(unreal.ComponentMobility.MOVABLE)
    plc.set_intensity(intensity)
    plc.set_attenuation_radius(radius)
    plc.set_light_color(unreal.LinearColor(color[0], color[1], color[2], 1.0))
    plc.set_editor_property("cast_shadows", False)
    return lt


def spawn_world_vfx(label: str, folder: str, ns_asset, loc, rot=(0.0, 0.0, 0.0), scale: float = 1.0):
    if ns_asset is None:
        return None
    act = eas.spawn_actor_from_class(
        unreal.NiagaraActor,
        unreal.Vector(loc[0], loc[1], loc[2]),
        unreal.Rotator(rot[0], rot[1], rot[2]),
    )
    tag_demo(act, label, folder)
    nc = act.niagara_component
    nc.set_asset(ns_asset)
    nc.set_world_scale3d(unreal.Vector(scale, scale, scale))
    nc.set_editor_property("affect_dynamic_indirect_lighting", False)
    nc.set_editor_property("cast_shadow", False)
    nc.set_auto_destroy(False)
    return act


def build_course():
    clear_previous_demo_actors()

    # Position PlayerStart cleanly at Zone 01 Awakening Hall
    for act in eas.get_all_level_actors():
        if isinstance(act, unreal.PlayerStart):
            act.set_actor_location_and_rotation(
                unreal.Vector(3880.0, 0.0, 902.0),
                unreal.Rotator(0.0, 0.0, 0.0),
                False,
                True,
            )
            break

    # =======================================================================
    # ZONE 01: AWAKENING HALL & SPRINT / JUMP / DOUBLE-JUMP RUNWAY
    # X: 3600 .. 9200, Z = 800
    # =======================================================================
    F1 = "Zone01_AwakeningHall"
    build_deck("DEMO_Z01_StartDeck", F1, 3600.0, 5600.0, 600.0, 800.0, with_rails=True)
    build_deck("DEMO_Z01_MidDeck", F1, 6150.0, 7350.0, 500.0, 800.0, with_rails=True)
    build_deck("DEMO_Z01_EndDeck", F1, 8370.0, 9300.0, 500.0, 800.0, with_rails=True)

    # Hall architecture, overhead trusses, pipes, dust motes, lighting
    for idx, tx in enumerate((4200.0, 5200.0, 6750.0, 8800.0)):
        spawn_mesh(f"DEMO_Z01_Truss_{idx}", F1, SM_TRUSS, (tx, 0.0, 1340.0), rot=(0.0, 90.0, 0.0), scale=(1.4, 1.0, 1.0), no_collision=True)
        spawn_light(f"DEMO_Z01_Light_{idx}", F1, (tx, 0.0, 1230.0), (0.72, 0.90, 1.0) if idx % 2 == 0 else (1.0, 0.78, 0.56), 4200.0, 1800.0)
    spawn_mesh("DEMO_Z01_BackWall", F1, SM_CUBE, (3580.0, 0.0, 1060.0), scale=(0.4, 12.4, 5.4), mat_override=MI_GUNMETAL)
    spawn_mesh("DEMO_Z01_PipeL", F1, SM_PIPE, (4600.0, -560.0, 1140.0), scale=(2.4, 1.0, 1.0), no_collision=True)
    spawn_mesh("DEMO_Z01_PipeR", F1, SM_PIPE, (4600.0, 560.0, 1140.0), scale=(2.4, 1.0, 1.0), no_collision=True)
    spawn_mesh("DEMO_Z01_ExitDoor", F1, SM_DOOR, (9250.0, 0.0, 800.0))
    spawn_world_vfx("DEMO_Z01_Dust", F1, NS_DUST_MOTES, (4800.0, 0.0, 980.0), scale=1.5)

    spawn_checkpoint("DEMO_CKPT_00_Awakening", F1, (3950.0, 0.0, 980.0), (220.0, 520.0, 180.0), "ZONE 01 - AWAKENING HALL")
    spawn_tutorial("DEMO_TUT_01_SprintJump", F1, (4850.0, 0.0, 980.0), (550.0, 520.0, 180.0), "TUT_Z01_Jump", "[SHIFT + SPACE]", "SPRINT & JUMP", "Build momentum and leap across the reactor gap")
    spawn_tutorial("DEMO_TUT_02_DoubleJump", F1, (6850.0, 0.0, 980.0), (520.0, 480.0, 180.0), "TUT_Z01_DblJump", "[SPACE x2]", "MID-AIR DOUBLE JUMP", "Press Jump a second time mid-air to clear wide chasms")
    spawn_checkpoint("DEMO_PIT_Z01", F1, (6500.0, 0.0, 180.0), (3200.0, 2200.0, 160.0), "", is_pit_reset=True)

    # =======================================================================
    # ZONE 02: HIGH-SPEED SLIDE CONDUIT
    # X: 9300 .. 15400, Z: 800 -> 380
    # =======================================================================
    F2 = "Zone02_SlideConduit"
    # Downhill slope ramp from (9300, Z=800) to (10900, Z=380): dx=1600, dz=-420 -> length=1654, pitch=-14.7 deg
    ramp_len = math.hypot(1600.0, 420.0)
    ramp_pitch = -math.degrees(math.atan2(420.0, 1600.0))
    spawn_mesh(
        "DEMO_Z02_SlopeRamp",
        F2,
        SM_CUBE,
        (10100.0, 0.0, 590.0 - 15.0),
        rot=(ramp_pitch, 0.0, 0.0),
        scale=(ramp_len / 100.0 + 0.4, 8.0, 0.30),
        mat_override=MI_GUNMETAL,
    )
    build_deck("DEMO_Z02_ConduitDeck", F2, 10880.0, 14050.0, 400.0, 380.0, with_rails=True)
    build_deck("DEMO_Z02_LandingDeck", F2, 14950.0, 15500.0, 480.0, 380.0, with_rails=True)

    # 3 staggered industrial Slide Gates (underside at Z = 380 + 118 = 498 cm; standing 192cm blocked, sliding 112cm clears!)
    for idx, gx in enumerate((11550.0, 12450.0, 13350.0)):
        spawn_mesh(f"DEMO_Z02_SlideGate_{idx}", F2, SM_SLIDE_ARCH, (gx, 0.0, 384.0))
        spawn_light(f"DEMO_Z02_GateLight_{idx}", F2, (gx, 0.0, 740.0), (1.0, 0.58, 0.18), 3200.0, 1300.0)
    spawn_world_vfx("DEMO_Z02_SteamL", F2, NS_STEAM_JET, (12000.0, -370.0, 410.0), scale=0.8)
    spawn_world_vfx("DEMO_Z02_SteamR", F2, NS_STEAM_JET, (12900.0, 370.0, 410.0), scale=0.8)

    spawn_tutorial("DEMO_TUT_03_Slide", F2, (10400.0, 0.0, 680.0), (1050.0, 440.0, 260.0), "TUT_Z02_Slide", "[CTRL]", "DOWNHILL MOMENTUM SLIDE", "Hold Crouch while sprinting downhill to accelerate under low gates", "ZONE 02 - HIGH-SPEED SLIDE CONDUIT")
    spawn_tutorial("DEMO_TUT_04_SlideJump", F2, (13750.0, 0.0, 550.0), (380.0, 420.0, 180.0), "TUT_Z02_SlideJump", "[CTRL -> SPACE]", "SLIDE-JUMP LAUNCH", "Jump directly out of a slide to preserve full horizontal speed")
    spawn_checkpoint("DEMO_PIT_Z02", F2, (14500.0, 0.0, -240.0), (1600.0, 2000.0, 160.0), "", is_pit_reset=True)

    # =======================================================================
    # ZONE 03: CHAINED WALL-RUN CANYON
    # X: 15500 .. 22600, Z: 380 -> 520
    # =======================================================================
    F3 = "Zone03_WallRunCanyon"
    build_deck("DEMO_Z03_EntryDeck", F3, 15500.0, 16300.0, 480.0, 380.0, with_rails=True)
    build_deck("DEMO_Z03_ExitDeck", F3, 21850.0, 22700.0, 520.0, 520.0, with_rails=True)

    spawn_checkpoint("DEMO_CKPT_01_WallRunCanyon", F3, (15750.0, 0.0, 560.0), (220.0, 480.0, 180.0), "CHECKPOINT SAVED // WALL-RUN CANYON")
    spawn_tutorial("DEMO_TUT_05_WallRun", F3, (16050.0, 0.0, 560.0), (420.0, 480.0, 200.0), "TUT_Z03_WallRun", "[JUMP TO CYAN WALL]", "CHAINED WALL-RUN & WALL-JUMP", "Run along cyan bulkheads and press SPACE to leap to the opposite wall", "ZONE 03 - CHAINED WALL-RUN CANYON")

    # 6 alternating Left/Right Wall-Run Bulkheads (each 800 cm long = 2 SM_WallRunPanel units)
    canyon_walls = [
        (16750.0, -330.0, 490.0),  # Left 1
        (17650.0, 330.0, 520.0),   # Right 2
        (18550.0, -330.0, 550.0),  # Left 3
        (19450.0, 330.0, 580.0),   # Right 4
        (20350.0, -330.0, 610.0),  # Left 5
        (21250.0, 330.0, 630.0),   # Right 6 -> exits onto Z=520 deck
    ]
    for idx, (wx, wy, wz) in enumerate(canyon_walls):
        spawn_mesh(f"DEMO_Z03_WR_{idx}_A", F3, SM_WALLRUN, (wx - 200.0, wy, wz))
        spawn_mesh(f"DEMO_Z03_WR_{idx}_B", F3, SM_WALLRUN, (wx + 200.0, wy, wz))
        spawn_light(f"DEMO_Z03_WRLight_{idx}", F3, (wx, 0.0, wz + 280.0), (0.18, 0.90, 1.0), 3600.0, 1600.0)

    # Optional upper speedrunner grapple line
    for idx, gx in enumerate((17400.0, 19200.0, 21000.0)):
        spawn_mesh(f"DEMO_Z03_HighTruss_{idx}", F3, SM_TRUSS, (gx, 0.0, 1280.0), rot=(0.0, 90.0, 0.0), no_collision=True)
        spawn_grapple_node(f"DEMO_Z03_SpeedGrapple_{idx}", F3, (gx, 0.0, 1140.0), 1.35)

    spawn_checkpoint("DEMO_PIT_Z03", F3, (19100.0, 0.0, -320.0), (3800.0, 2400.0, 180.0), "", is_pit_reset=True)

    # =======================================================================
    # ZONE 04: VERTICAL ASCENT SHAFT (WALL-CLIMB & LEDGE MANTLE)
    # X: 22700 .. 26500, Z: 520 -> 1480 (4 tiers of +240 cm)
    # =======================================================================
    F4 = "Zone04_AscentShaft"
    build_deck("DEMO_Z04_BaseDeck", F4, 22700.0, 23600.0, 520.0, 520.0, with_rails=True)
    spawn_checkpoint("DEMO_CKPT_02_AscentShaft", F4, (22950.0, 0.0, 700.0), (220.0, 480.0, 180.0), "CHECKPOINT SAVED // ASCENT SHAFT")
    spawn_tutorial("DEMO_TUT_06_WallClimb", F4, (23300.0, 0.0, 700.0), (380.0, 480.0, 200.0), "TUT_Z04_Climb", "[FACE WALL + JUMP]", "WALL-CLIMB & LEDGE MANTLE", "Jump straight into lit rung walls holding W to climb and auto-vault the ledge", "ZONE 04 - VERTICAL ASCENT SHAFT")

    # Tier 1: Climb at X=23600 from Z=520 -> Z=760
    spawn_mesh("DEMO_Z04_Climb1", F4, SM_CLIMB, (23600.0, 0.0, 630.0), rot=(0.0, 90.0, 0.0))
    build_deck("DEMO_Z04_Tier1Deck", F4, 23615.0, 24400.0, 420.0, 760.0, with_rails=True)

    # Tier 2: Climb at X=24400 from Z=760 -> Z=1000
    spawn_mesh("DEMO_Z04_Climb2", F4, SM_CLIMB, (24400.0, 0.0, 870.0), rot=(0.0, 90.0, 0.0))
    build_deck("DEMO_Z04_Tier2Deck", F4, 24415.0, 25050.0, 420.0, 1000.0, with_rails=True)

    # Side Wall-Run transfer from X=25050..25650 at Z=1000 -> Tier 3 at Z=1240
    spawn_mesh("DEMO_Z04_SideWR", F4, SM_WALLRUN, (25350.0, 360.0, 1140.0))
    build_deck("DEMO_Z04_Tier3Deck", F4, 25550.0, 26000.0, 420.0, 1040.0, with_rails=True)
    spawn_mesh("DEMO_Z04_Climb3", F4, SM_CLIMB, (26000.0, 0.0, 1150.0), rot=(0.0, 90.0, 0.0))
    build_deck("DEMO_Z04_Tier3Top", F4, 26015.0, 26450.0, 440.0, 1260.0, with_rails=True)

    # Tier 4 final climb -> Upper Overpass Bridge at Z=1480
    spawn_mesh("DEMO_Z04_Climb4", F4, SM_CLIMB, (26450.0, 0.0, 1360.0), rot=(0.0, 90.0, 0.0))
    build_deck("DEMO_Z04_UpperBridge", F4, 26465.0, 27300.0, 520.0, 1480.0, with_rails=True)

    for idx, (lx, lz) in enumerate(((23500.0, 950.0), (24700.0, 1280.0), (26100.0, 1680.0))):
        spawn_light(f"DEMO_Z04_Light_{idx}", F4, (lx, 0.0, lz), (0.24, 0.94, 0.86), 4000.0, 1800.0)
    spawn_world_vfx("DEMO_Z04_Sparks", F4, NS_CONDUIT_SPARKS, (24380.0, -380.0, 980.0), scale=0.8)
    spawn_checkpoint("DEMO_PIT_Z04", F4, (25000.0, 0.0, -100.0), (2400.0, 2200.0, 180.0), "", is_pit_reset=True)

    # =======================================================================
    # ZONE 05: GRAPPLE TRANSIT BAY
    # X: 27300 .. 34400, Z: 1480 -> 1560 (5 sequenced Orange Grapple Anchors)
    # =======================================================================
    F5 = "Zone05_GrappleBay"
    spawn_checkpoint("DEMO_CKPT_03_GrappleBay", F5, (26750.0, 0.0, 1660.0), (220.0, 480.0, 180.0), "CHECKPOINT SAVED // GRAPPLE TRANSIT BAY")
    spawn_tutorial("DEMO_TUT_07_Grapple", F5, (27080.0, 0.0, 1660.0), (360.0, 480.0, 200.0), "TUT_Z05_Grapple", "[MB4 -> SPACE]", "GRAPPLE HOOK & JUMP-CANCEL", "Press Mouse Button 4 on orange beacons; press SPACE mid-pull to launch forward & keep Double Jump", "ZONE 05 - GRAPPLE TRANSIT BAY")

    grapple_pts = [
        (28250.0, -120.0, 1940.0),
        (29550.0, 140.0, 1980.0),
        (30850.0, -140.0, 2020.0),
        (32150.0, 120.0, 2040.0),
        (33450.0, 0.0, 2000.0),
    ]
    for idx, gp in enumerate(grapple_pts):
        spawn_mesh(f"DEMO_Z05_Gantry_{idx}", F5, SM_TRUSS, (gp[0], 0.0, gp[2] + 150.0), rot=(0.0, 90.0, 0.0), scale=(1.5, 1.0, 1.0), no_collision=True)
        spawn_grapple_node(f"DEMO_Z05_Anchor_{idx}", F5, gp, 1.45)
        spawn_light(f"DEMO_Z05_Light_{idx}", F5, (gp[0], gp[1], gp[2] - 120.0), (1.0, 0.56, 0.16), 3800.0, 1700.0)

    # Mid-transit floating relay platforms so flow feels fast yet forgiving
    build_deck("DEMO_Z05_RelayA", F5, 29700.0, 30300.0, 320.0, 1520.0)
    build_deck("DEMO_Z05_RelayB", F5, 32300.0, 32900.0, 320.0, 1540.0)
    build_deck("DEMO_Z05_ArrivalDeck", F5, 34200.0, 34700.0, 900.0, 1560.0)
    spawn_checkpoint("DEMO_PIT_Z05", F5, (30800.0, 0.0, 620.0), (4200.0, 2800.0, 180.0), "", is_pit_reset=True)

    # =======================================================================
    # ZONE 06: ARMORY, FIRING RANGE & WEAPON MECHANICS (LANES A / B / C)
    # X: 34700 .. 39200, Z = 1560
    # =======================================================================
    F6 = "Zone06_ArmoryRange"
    build_deck("DEMO_Z06_MainDeck", F6, 34700.0, 39200.0, 1100.0, 1560.0, with_rails=True)
    spawn_mesh("DEMO_Z06_EntryDoor", F6, SM_DOOR, (34650.0, 0.0, 1560.0))
    spawn_mesh("DEMO_Z06_ExitDoor", F6, SM_DOOR, (39180.0, 0.0, 1560.0))
    spawn_checkpoint("DEMO_CKPT_04_Armory", F6, (34900.0, 0.0, 1740.0), (220.0, 960.0, 180.0), "CHECKPOINT SAVED // TACTICAL ARMORY")

    for idx, lx in enumerate((35600.0, 37000.0, 38400.0)):
        spawn_mesh(f"DEMO_Z06_Truss_{idx}", F6, SM_TRUSS, (lx, 0.0, 2160.0), rot=(0.0, 90.0, 0.0), scale=(2.6, 1.0, 1.0), no_collision=True)
        spawn_light(f"DEMO_Z06_Light_{idx}", F6, (lx, 0.0, 2040.0), (0.82, 0.94, 1.0), 4800.0, 2200.0)

    # Lane dividers
    spawn_mesh("DEMO_Z06_DividerL", F6, SM_PILLAR, (36500.0, -360.0, 1560.0))
    spawn_mesh("DEMO_Z06_DividerR", F6, SM_PILLAR, (36500.0, 360.0, 1560.0))

    # Lane A (Y = -680): Equip, Fire, Reload
    spawn_weapon_pickup("DEMO_Z06_AR_LaneA", F6, (35650.0, -760.0, 1650.0), DA_AR)
    spawn_weapon_pickup("DEMO_Z06_SG_LaneA", F6, (35650.0, -560.0, 1650.0), DA_SG)
    spawn_tutorial("DEMO_TUT_08_FireReload", F6, (35750.0, -680.0, 1740.0), (450.0, 300.0, 180.0), "TUT_Z06_Fire", "[E] EQUIP  [LMB] FIRE  [R] RELOAD", "DATA-DRIVEN WEAPONS", "Pick up the Assault Rifle or Boost Shotgun and engage range drones", "ZONE 06 - TACTICAL ARMORY & FIRING RANGE")
    spawn_drone("DEMO_Z06_RangeDrone_A1", F6, (37200.0, -720.0, 1780.0), patrol=False)
    spawn_drone("DEMO_Z06_RangeDrone_A2", F6, (37900.0, -640.0, 1840.0), patrol=True, patrol_offset=(0.0, 260.0, 0.0))

    # Lane B (Y = 0): Weapon Throw [G]
    spawn_weapon_pickup("DEMO_Z06_ThrowAR_1", F6, (35650.0, -90.0, 1650.0), DA_AR)
    spawn_weapon_pickup("DEMO_Z06_ThrowAR_2", F6, (35650.0, 90.0, 1650.0), DA_AR)
    spawn_tutorial("DEMO_TUT_09_Throw", F6, (35750.0, 0.0, 1740.0), (450.0, 280.0, 180.0), "TUT_Z06_Throw", "[G] THROW WEAPON", "BALLISTIC WEAPON THROW", "Hurl your equipped gun at close targets for high-speed impact shatter")
    spawn_drone("DEMO_Z06_ThrowTargetDrone", F6, (36850.0, 0.0, 1740.0), patrol=False)

    # Lane C (Y = +680): Armor vs Weak-Point Crit Showcase
    spawn_weapon_pickup("DEMO_Z06_AR_LaneC", F6, (35650.0, 680.0, 1650.0), DA_AR)
    spawn_tutorial("DEMO_TUT_10_WeakPoint", F6, (35750.0, 680.0, 1740.0), (450.0, 300.0, 180.0), "TUT_Z06_Crit", "[AIM FOR GLOWING CORE]", "ARMOR [0.1x] VS WEAK-POINT [2.0x CRIT]", "Gold hitmarkers signal 2x Weak-Point Crits; grey X signals Armor Deflection")
    spawn_drone("DEMO_Z06_CritTargetDrone", F6, (37150.0, 680.0, 1760.0), patrol=False)

    # =======================================================================
    # ZONE 07: RECOIL-BOOST LAUNCH TOWER (DA_BoostShotgun + Alt Rifle Route)
    # X: 39200 .. 43800, Z: 1560 -> 2380
    # =======================================================================
    F7 = "Zone07_RecoilTower"
    build_deck("DEMO_Z07_EntryDeck", F7, 39200.0, 40200.0, 600.0, 1560.0, with_rails=True)
    spawn_checkpoint("DEMO_CKPT_05_RecoilTower", F7, (39450.0, 0.0, 1740.0), (220.0, 520.0, 180.0), "CHECKPOINT SAVED // RECOIL-BOOST TOWER")
    spawn_weapon_pickup("DEMO_Z07_BoostSG_1", F7, (39750.0, -180.0, 1650.0), DA_SG)
    spawn_weapon_pickup("DEMO_Z07_BoostSG_2", F7, (39750.0, 180.0, 1650.0), DA_SG)
    spawn_tutorial("DEMO_TUT_11_RecoilBoost", F7, (39850.0, 0.0, 1740.0), (420.0, 520.0, 200.0), "TUT_Z07_Boost", "[JUMP + AIM DOWN + LMB]", "SHOTGUN RECOIL-BOOST JUMPING", "Fire Boost Shotgun backward or downward mid-air to blast across gaps & vertical shafts!", "ZONE 07 - RECOIL-BOOST LAUNCH TOWER")

    # Horizontal recoil gap (40200 -> 41100 = 900 cm) + side backup wall-run
    spawn_mesh("DEMO_Z07_BackupWR", F7, SM_WALLRUN, (40650.0, -440.0, 1680.0), scale=(1.6, 1.0, 1.0))
    build_deck("DEMO_Z07_TowerBase", F7, 41100.0, 42100.0, 600.0, 1560.0, with_rails=True)

    # Vertical Boost Chimney Tier 1 (Z = 1560 -> 1970, +410 cm) & Tier 2 (Z = 1970 -> 2380, +410 cm)
    build_deck("DEMO_Z07_ChimneyTier1", F7, 42100.0, 42950.0, 560.0, 1970.0, with_rails=True)
    build_deck("DEMO_Z07_ChimneyTop", F7, 42950.0, 43900.0, 560.0, 2380.0, with_rails=True)

    # Alternate Climb + Grapple side-route on Y=+460 so Assault Rifle runners never get soft-locked!
    spawn_mesh("DEMO_Z07_AltClimb1", F7, SM_CLIMB, (42090.0, 380.0, 1760.0), rot=(0.0, 90.0, 0.0))
    spawn_grapple_node("DEMO_Z07_AltGrapple1", F7, (42150.0, 420.0, 2120.0), 1.3)
    spawn_mesh("DEMO_Z07_AltClimb2", F7, SM_CLIMB, (42940.0, 380.0, 2170.0), rot=(0.0, 90.0, 0.0))
    spawn_grapple_node("DEMO_Z07_AltGrapple2", F7, (43000.0, 420.0, 2530.0), 1.3)

    spawn_light("DEMO_Z07_Light1", F7, (41600.0, 0.0, 2100.0), (1.0, 0.56, 0.16), 4500.0, 2200.0)
    spawn_light("DEMO_Z07_Light2", F7, (42900.0, 0.0, 2680.0), (1.0, 0.64, 0.20), 4500.0, 2200.0)
    spawn_checkpoint("DEMO_PIT_Z07", F7, (41500.0, 0.0, 900.0), (2600.0, 2200.0, 180.0), "", is_pit_reset=True)

    # =======================================================================
    # ZONE 08: KATANA DOJO BRIDGE
    # X: 43900 .. 48500, Z = 2380
    # =======================================================================
    F8 = "Zone08_KatanaDojo"
    build_deck("DEMO_Z08_DojoBridgeA", F8, 43900.0, 46400.0, 360.0, 2380.0, with_rails=True)
    build_deck("DEMO_Z08_DojoBridgeB", F8, 47650.0, 48550.0, 520.0, 2380.0, with_rails=True)

    spawn_checkpoint("DEMO_CKPT_06_KatanaDojo", F8, (44150.0, 0.0, 2560.0), (220.0, 360.0, 180.0), "CHECKPOINT SAVED // KATANA DOJO")
    spawn_tutorial("DEMO_TUT_12_Katana", F8, (44600.0, 0.0, 2560.0), (480.0, 360.0, 200.0), "TUT_Z08_Katana", "[V / MIDDLE MOUSE]", "FIRST-PERSON KATANA & BOUNCE", "Slash close-range drones with alternating katana combos; grapple + slash aerial drones to bounce skyward!", "ZONE 08 - KATANA DOJO BRIDGE")

    # 2 close-range duel drones on the bridge + 2 aerial bounce drones across the 1250 cm gap!
    spawn_drone("DEMO_Z08_DuelDrone_1", F8, (45300.0, -110.0, 2510.0), patrol=False)
    spawn_drone("DEMO_Z08_DuelDrone_2", F8, (45950.0, 110.0, 2510.0), patrol=False)
    spawn_drone("DEMO_Z08_BounceDrone_1", F8, (46850.0, 0.0, 2540.0), patrol=False)
    spawn_drone("DEMO_Z08_BounceDrone_2", F8, (47300.0, 0.0, 2640.0), patrol=False)

    for idx, lx in enumerate((44800.0, 46000.0, 47400.0)):
        spawn_light(f"DEMO_Z08_Light_{idx}", F8, (lx, 0.0, 2780.0), (0.16, 0.94, 1.0), 3800.0, 1800.0)
    spawn_checkpoint("DEMO_PIT_Z08", F8, (46200.0, 0.0, 1650.0), (2600.0, 2200.0, 180.0), "", is_pit_reset=True)

    # =======================================================================
    # ZONE 09: GRAND AERIAL DRONE HANGAR (FINAL SYNTHESIS GAUNTLET)
    # X: 48550 .. 57200, Z: 2380 -> 2520 (8 SkyDrones + WallRuns + Grapples)
    # =======================================================================
    F9 = "Zone09_DroneHangar"
    build_deck("DEMO_Z09_LaunchDeck", F9, 48550.0, 49500.0, 680.0, 2380.0, with_rails=True)
    spawn_checkpoint("DEMO_CKPT_07_DroneHangar", F9, (48780.0, 0.0, 2560.0), (220.0, 620.0, 180.0), "CHECKPOINT SAVED // GRAND DRONE HANGAR")
    spawn_weapon_pickup("DEMO_Z09_HangarAR", F9, (49100.0, -260.0, 2470.0), DA_AR)
    spawn_weapon_pickup("DEMO_Z09_HangarSG", F9, (49100.0, 260.0, 2470.0), DA_SG)
    spawn_tutorial("DEMO_TUT_13_Synthesis", F9, (49200.0, 0.0, 2560.0), (380.0, 620.0, 220.0), "TUT_Z09_Hangar", "[GRAPPLE -> KATANA -> DOUBLE JUMP]", "AERIAL SYNTHESIS GAUNTLET", "Chain moving-drone grapples, katana bounces, wall-runs, and shotgun boosts across the hangar!", "ZONE 09 - GRAND AERIAL DRONE HANGAR")

    # Mid-air relay islands
    build_deck("DEMO_Z09_Island1", F9, 51400.0, 52100.0, 380.0, 2440.0)
    build_deck("DEMO_Z09_Island2", F9, 54200.0, 54900.0, 380.0, 2480.0)

    # Flank Wall-Run wings
    for idx, (wx, wy, wz) in enumerate(((50600.0, -680.0, 2540.0), (52900.0, 680.0, 2580.0), (55700.0, -680.0, 2620.0), (55700.0, 680.0, 2620.0))):
        spawn_mesh(f"DEMO_Z09_FlankWR_{idx}_A", F9, SM_WALLRUN, (wx - 200.0, wy, wz))
        spawn_mesh(f"DEMO_Z09_FlankWR_{idx}_B", F9, SM_WALLRUN, (wx + 200.0, wy, wz))

    # Overhead Grapple Anchors & Trusses
    for idx, gx in enumerate((50400.0, 52600.0, 54600.0, 56300.0)):
        spawn_mesh(f"DEMO_Z09_Truss_{idx}", F9, SM_TRUSS, (gx, 0.0, 3260.0), rot=(0.0, 90.0, 0.0), scale=(2.2, 1.0, 1.0), no_collision=True)
        spawn_grapple_node(f"DEMO_Z09_Grapple_{idx}", F9, (gx, 0.0, 3040.0), 1.45)
        spawn_light(f"DEMO_Z09_Light_{idx}", F9, (gx, 0.0, 2940.0), (0.65, 0.88, 1.0), 5500.0, 2600.0)

    # 8 BP_SkyDrone units (4 stationary stepping-stones + 4 horizontal patrolling units)
    hangar_drones = [
        ("DEMO_Z09_Drone_01", (50150.0, 0.0, 2560.0), False, (0, 0, 0), 1.3, 0.0),
        ("DEMO_Z09_Drone_02", (50900.0, 0.0, 2640.0), True, (0.0, 540.0, 0.0), 1.35, 0.8),
        ("DEMO_Z09_Drone_03", (52650.0, -180.0, 2600.0), False, (0, 0, 0), 1.3, 1.4),
        ("DEMO_Z09_Drone_04", (53450.0, 0.0, 2680.0), True, (0.0, -560.0, 0.0), 1.40, 2.1),
        ("DEMO_Z09_Drone_05", (53900.0, 220.0, 2620.0), False, (0, 0, 0), 1.3, 2.8),
        ("DEMO_Z09_Drone_06", (55450.0, 0.0, 2660.0), True, (0.0, 580.0, 0.0), 1.35, 3.5),
        ("DEMO_Z09_Drone_07", (56150.0, -240.0, 2700.0), False, (0, 0, 0), 1.3, 4.2),
        ("DEMO_Z09_Drone_08", (56550.0, 240.0, 2700.0), True, (0.0, -440.0, 0.0), 1.25, 4.9),
    ]
    for d_lbl, d_loc, d_pat, d_off, d_spd, d_ph in hangar_drones:
        spawn_drone(d_lbl, F9, d_loc, patrol=d_pat, patrol_offset=d_off, patrol_speed=d_spd, phase=d_ph)

    spawn_world_vfx("DEMO_Z09_DustMotes", F9, NS_DUST_MOTES, (53000.0, 0.0, 2650.0), scale=2.2)
    spawn_checkpoint("DEMO_PIT_Z09", F9, (53000.0, 0.0, 1550.0), (4800.0, 3200.0, 200.0), "", is_pit_reset=True)

    # =======================================================================
    # ZONE 10: PRE-BOSS THRESHOLD & COLOSSAL VERTICAL BOSS ARENA
    # Threshold X: 57200 .. 58950, Arena Center = (61800, 0, 2520), Radius = 2850 cm
    # =======================================================================
    F10 = "Zone10_ColossalBossArena"
    ARENA_CX, ARENA_CY, ARENA_Z = 61800.0, 0.0, 2520.0
    ARENA_R = 2850.0

    # Pre-Boss Airlock Threshold + Checkpoint #8 + Fresh Weapon Pedestals
    build_deck("DEMO_Z10_ThresholdDeck", F10, 57150.0, 59000.0, 720.0, ARENA_Z, with_rails=True)
    spawn_checkpoint("DEMO_CKPT_08_PreBossThreshold", F10, (57650.0, 0.0, ARENA_Z + 180.0), (240.0, 650.0, 180.0), "FINAL CHECKPOINT // AEGIS SANCTUM THRESHOLD")
    spawn_weapon_pickup("DEMO_Z10_Threshold_AR", F10, (58250.0, -320.0, ARENA_Z + 90.0), DA_AR)
    spawn_weapon_pickup("DEMO_Z10_Threshold_SG", F10, (58250.0, 320.0, ARENA_Z + 90.0), DA_SG)
    spawn_mesh("DEMO_Z10_SanctumGate", F10, SM_DOOR, (58950.0, 0.0, ARENA_Z), scale=(1.2, 1.25, 1.2))

    # Colossal Arena Main Floor (5800 x 5800 cm, top surface strictly at Z = 2520)
    build_deck("DEMO_Z10_ArenaFloor", F10, ARENA_CX - 2900.0, ARENA_CX + 2900.0, 2900.0, ARENA_Z, with_rails=False)

    # Spawn & Configure BP_DemoBoss at exact arena center (61800, 0, 2520) facing the entrance (-X, Yaw=180)
    boss = eas.spawn_actor_from_class(
        BOSS_CLS,
        unreal.Vector(ARENA_CX, ARENA_CY, ARENA_Z),
        unreal.Rotator(0.0, 180.0, 0.0),
    )
    tag_demo(boss, "DEMO_Boss_AegisConstruct", F10)
    boss.set_editor_property("start_dormant", True)
    boss.set_editor_property("intro_reveal_duration", 3.2)
    boss.set_editor_property("shockwave_max_radius", 2950.0)
    boss.set_editor_property("beam_max_range", 3050.0)
    boss.set_editor_property("beam_height_above_floor", 148.0)
    drone_offs = [
        unreal.Vector(860.0, -880.0, 470.0),
        unreal.Vector(860.0, 880.0, 470.0),
        unreal.Vector(-620.0, 0.0, 520.0),
    ]
    try:
        boss.set_editor_property("phase2_drone_offsets", drone_offs)
    except Exception:
        boss.set_editor_property("phase_2_drone_offsets", drone_offs)
    if BP_DRONE:
        boss.set_editor_property("drone_spawn_class", DRONE_CLS)

    # Boss Activation Trigger just inside the doorway (X = 59380)
    spawn_checkpoint(
        "DEMO_TRIG_Z10_BossRevealStart",
        F10,
        (59380.0, 0.0, ARENA_Z + 220.0),
        (240.0, 950.0, 240.0),
        "",
        boss_actor=boss,
    )

    # Continuous 16-segment Perimeter Wall-Run Ring (Radius = 2820 cm; skip segment facing entrance gate at 180 deg)
    ring_segs = 16
    for i in range(ring_segs):
        ang_deg = i * (360.0 / ring_segs)
        # Leave doorway entrance open at 180 deg
        if abs(((ang_deg - 180.0 + 180.0) % 360.0) - 180.0) < 12.0:
            continue
        rad = math.radians(ang_deg)
        wx = ARENA_CX + math.cos(rad) * 2820.0
        wy = ARENA_CY + math.sin(rad) * 2820.0
        tangent_yaw = ang_deg + 90.0
        # Double-tier tall perimeter wall-run ring
        spawn_mesh(f"DEMO_Z10_PerimWR_Lo_{i}", F10, SM_WALLRUN, (wx, wy, ARENA_Z + 170.0), rot=(0.0, tangent_yaw, 0.0), scale=(2.75, 1.2, 1.35))
        spawn_mesh(f"DEMO_Z10_PerimWR_Hi_{i}", F10, SM_WALLRUN, (wx, wy, ARENA_Z + 520.0), rot=(0.0, tangent_yaw, 0.0), scale=(2.75, 1.2, 1.35))

    # 6 Beveled Mid-Height Cover Pillars arranged symmetrically at Radius = 1280 cm (blocks Sweeping Beams cleanly)
    for i in range(6):
        ang_deg = 30.0 + i * 60.0
        rad = math.radians(ang_deg)
        px = ARENA_CX + math.cos(rad) * 1280.0
        py = ARENA_CY + math.sin(rad) * 1280.0
        spawn_mesh(f"DEMO_Z10_CoverPillar_{i}", F10, SM_PILLAR, (px, py, ARENA_Z), rot=(0.0, ang_deg, 0.0), scale=(1.2, 1.2, 1.15))

    # 4 Elevated Outer Catwalk Balconies at 45, 135, 225, 315 deg (Radius = 2220 cm, Z = ARENA_Z + 440)
    for i, ang_deg in enumerate((45.0, 135.0, 225.0, 315.0)):
        rad = math.radians(ang_deg)
        bx = ARENA_CX + math.cos(rad) * 2220.0
        by = ARENA_CY + math.sin(rad) * 2220.0
        bz = ARENA_Z + 440.0
        spawn_mesh(f"DEMO_Z10_Catwalk_{i}", F10, SM_FLOOR, (bx, by, bz), rot=(0.0, ang_deg + 90.0, 0.0), scale=(1.8, 1.3, 1.0))
        spawn_mesh(f"DEMO_Z10_CatwalkCol_{i}", F10, SM_PILLAR, (bx, by, ARENA_Z), scale=(0.85, 0.85, 1.80))
        if i % 2 == 0:
            spawn_weapon_pickup(f"DEMO_Z10_ArenaSG_{i}", F10, (bx, by, bz + 85.0), DA_SG)
        else:
            spawn_weapon_pickup(f"DEMO_Z10_ArenaAR_{i}", F10, (bx, by, bz + 85.0), DA_AR)

    # 8 High Orange "GrapplePoint" Towers encircling the upper arena ring (Radius = 2120 cm, Z = ARENA_Z + 860)
    for i in range(8):
        ang_deg = i * 45.0
        rad = math.radians(ang_deg)
        tx = ARENA_CX + math.cos(rad) * 2120.0
        ty = ARENA_CY + math.sin(rad) * 2120.0
        tz = ARENA_Z + 860.0
        spawn_mesh(f"DEMO_Z10_TowerMast_{i}", F10, SM_CUBE, (tx + math.cos(rad) * 240.0, ty + math.sin(rad) * 240.0, ARENA_Z + 430.0), scale=(0.45, 0.45, 8.6), mat_override=MI_GUNMETAL)
        spawn_grapple_node(f"DEMO_Z10_GrappleTower_{i}", F10, (tx, ty, tz), 1.55)
        spawn_light(f"DEMO_Z10_ArenaLight_{i}", F10, (tx, ty, tz - 140.0), (0.76, 0.90, 1.0) if i % 2 == 0 else (1.0, 0.62, 0.24), 5600.0, 2600.0)

    # Dramatic center spotlight over Boss Pedestal + ambient motes + safety pit volume below arena
    spawn_light("DEMO_Z10_BossKeyLight", F10, (ARENA_CX, ARENA_CY, ARENA_Z + 1150.0), (1.0, 0.88, 0.78), 7500.0, 3200.0)
    spawn_world_vfx("DEMO_Z10_ArenaDust", F10, NS_DUST_MOTES, (ARENA_CX, ARENA_CY, ARENA_Z + 380.0), scale=2.6)
    spawn_checkpoint("DEMO_PIT_Z10", F10, (ARENA_CX, ARENA_CY, ARENA_Z - 750.0), (4200.0, 4200.0, 200.0), "", is_pit_reset=True)

    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    total_demo = sum(1 for a in eas.get_all_level_actors() if a.get_actor_label().startswith("DEMO_"))
    print(f"=== GRAND 10-ZONE TUTORIAL-FIRST COURSE COMPLETE ({total_demo} DEMO_ actors placed & saved) ===")


build_course()
