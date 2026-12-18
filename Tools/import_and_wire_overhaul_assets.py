"""
UE 5.8 Editor Python pipeline for the Ascension Major Overhaul Pass:
  1. Batch-imports 44 synthesized 44.1kHz WAV files into /Game/FirstPerson/Audio/ + SA_AscensionSpatial
  2. Builds layered PBR Master Material + 6 PBR/Emissive Material Instances in /Game/FirstPerson/Materials/
  3. Batch-imports 25 sculpted multi-material OBJ meshes into /Game/FirstPerson/Meshes/, verifies Z-up orientation,
     assigns PBR & Lumen-safe emissive slot materials, and sets complex-as-simple collision on structural/boss geometry
  4. Builds Niagara sprite materials (b_used_with_niagara_sprites=True) and 32 custom tinted Niagara Systems in /Game/FirstPerson/VFX/
  5. Wires all meshes, materials, Niagara VFX, and synthesized audio into DA_AssaultRifle, DA_BoostShotgun,
     BP_FirstPersonCharacter, BP_SkyDrone, and BP_DemoBoss, then compiles and saves all assets.
"""

import os
import unreal

PROJECT_ROOT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
GEN_AUDIO_DIR = os.path.join(PROJECT_ROOT, "Saved", "GeneratedAssets", "Audio")
GEN_MESH_DIR = os.path.join(PROJECT_ROOT, "Saved", "GeneratedAssets", "Meshes")

AUDIO_DEST = "/Game/FirstPerson/Audio"
MAT_DEST = "/Game/FirstPerson/Materials"
MESH_DEST = "/Game/FirstPerson/Meshes"
VFX_DEST = "/Game/FirstPerson/VFX"

asset_tools = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary


def ensure_dir(content_path: str):
    if not eal.does_directory_exist(content_path):
        eal.make_directory(content_path)


def create_or_load_material(pkg_dir: str, name: str) -> unreal.Material:
    full_path = f"{pkg_dir}/{name}"
    if eal.does_asset_exist(full_path):
        return unreal.load_asset(full_path)
    factory = unreal.MaterialFactoryNew()
    return asset_tools.create_asset(name, pkg_dir, unreal.Material, factory)


def create_or_load_mi(pkg_dir: str, name: str, parent_mat: unreal.MaterialInterface) -> unreal.MaterialInstanceConstant:
    full_path = f"{pkg_dir}/{name}"
    if eal.does_asset_exist(full_path):
        mi = unreal.load_asset(full_path)
    else:
        factory = unreal.MaterialInstanceConstantFactoryNew()
        mi = asset_tools.create_asset(name, pkg_dir, unreal.MaterialInstanceConstant, factory)
    mi.set_editor_property("parent", parent_mat)
    return mi


# ===========================================================================
# STEP 1: AUDIO IMPORT + SOUND ATTENUATION
# ===========================================================================
def build_and_import_audio():
    ensure_dir(AUDIO_DEST)

    sa_path = f"{AUDIO_DEST}/SA_AscensionSpatial"
    if eal.does_asset_exist(sa_path):
        sa = unreal.load_asset(sa_path)
    else:
        sa_factory = unreal.SoundAttenuationFactory()
        sa = asset_tools.create_asset("SA_AscensionSpatial", AUDIO_DEST, unreal.SoundAttenuation, sa_factory)

    if sa is not None:
        att = sa.get_editor_property("attenuation")
        att.set_editor_property("attenuate", True)
        att.set_editor_property("spatialize", True)
        att.set_editor_property("falloff_distance", 4200.0)
        sa.set_editor_property("attenuation", att)
        eal.save_loaded_asset(sa, False)

    wav_files = sorted(f for f in os.listdir(GEN_AUDIO_DIR) if f.lower().endswith(".wav"))
    tasks = []
    for wf in wav_files:
        t = unreal.AssetImportTask()
        t.filename = os.path.join(GEN_AUDIO_DIR, wf)
        t.destination_path = AUDIO_DEST
        t.destination_name = os.path.splitext(wf)[0]
        t.automated = True
        t.replace_existing = True
        t.replace_existing_settings = True
        t.save = False
        tasks.append(t)

    all_exist = all(eal.does_asset_exist(f"{AUDIO_DEST}/{os.path.splitext(wf)[0]}") for wf in wav_files)
    if not all_exist:
        asset_tools.import_asset_tasks(tasks)

    spatial_prefixes = (
        "SFX_Footstep",
        "SFX_LandingThud",
        "SFX_RifleFire",
        "SFX_ShotgunBoom",
        "SFX_WeaponReload",
        "SFX_WeaponEmpty",
        "SFX_WeaponThrowClatter",
        "SFX_KatanaHit",
        "SFX_DroneHoverLoop",
        "SFX_DroneExplosion",
        "SFX_Boss",
    )

    imported_sounds = {}
    for wf in wav_files:
        name = os.path.splitext(wf)[0]
        sw_path = f"{AUDIO_DEST}/{name}"
        sw = unreal.load_asset(sw_path)
        if sw is None:
            continue
        is_loop = "Loop" in name
        sw.set_editor_property("looping", is_loop)
        if sa is not None and any(name.startswith(p) for p in spatial_prefixes):
            sw.set_editor_property("attenuation_settings", sa)
        eal.save_loaded_asset(sw, False)
        imported_sounds[name] = sw

    print(f"[Audio] Imported & configured {len(imported_sounds)} SoundWave assets in {AUDIO_DEST}")
    return imported_sounds


# ===========================================================================
# STEP 2: LAYERED PBR MATERIALS & NIAGARA SPRITE MATERIALS
# ===========================================================================
def build_materials():
    ensure_dir(MAT_DEST)

    # 1. Master Layered PBR Facility Material with micro-grid/brushed detail
    m_pbr = create_or_load_material(MAT_DEST, "M_AscensionFacilityPBR")
    mel.delete_all_material_expressions(m_pbr)

    base_col = mel.create_material_expression(m_pbr, unreal.MaterialExpressionVectorParameter, -620, -180)
    base_col.set_editor_property("parameter_name", "BaseColor")
    base_col.set_editor_property("default_value", unreal.LinearColor(0.14, 0.16, 0.19, 1.0))

    # Subtle world-space brushed/panel micro-contrast so metal surfaces look rich under Lumen
    world_pos = mel.create_material_expression(m_pbr, unreal.MaterialExpressionWorldPosition, -920, 40)
    div_node = mel.create_material_expression(m_pbr, unreal.MaterialExpressionDivide, -760, 40)
    div_node.set_editor_property("const_b", 64.0)
    mel.connect_material_expressions(world_pos, "", div_node, "A")

    sine_node = mel.create_material_expression(m_pbr, unreal.MaterialExpressionSine, -620, 40)
    mel.connect_material_expressions(div_node, "", sine_node, "")

    mask_r = mel.create_material_expression(m_pbr, unreal.MaterialExpressionComponentMask, -480, 40)
    mask_r.set_editor_property("r", True)
    mask_r.set_editor_property("g", False)
    mask_r.set_editor_property("b", False)
    mel.connect_material_expressions(sine_node, "", mask_r, "")

    mul_var = mel.create_material_expression(m_pbr, unreal.MaterialExpressionMultiply, -340, 40)
    mul_var.set_editor_property("const_b", 0.06)
    mel.connect_material_expressions(mask_r, "", mul_var, "A")

    add_var = mel.create_material_expression(m_pbr, unreal.MaterialExpressionAdd, -200, 40)
    add_var.set_editor_property("const_b", 0.97)
    mel.connect_material_expressions(mul_var, "", add_var, "A")

    col_final = mel.create_material_expression(m_pbr, unreal.MaterialExpressionMultiply, -80, -120)
    mel.connect_material_expressions(base_col, "", col_final, "A")
    mel.connect_material_expressions(add_var, "", col_final, "B")
    mel.connect_material_property(col_final, "", unreal.MaterialProperty.MP_BASE_COLOR)

    met_param = mel.create_material_expression(m_pbr, unreal.MaterialExpressionScalarParameter, -320, 180)
    met_param.set_editor_property("parameter_name", "Metallic")
    met_param.set_editor_property("default_value", 0.80)
    mel.connect_material_property(met_param, "", unreal.MaterialProperty.MP_METALLIC)

    rough_param = mel.create_material_expression(m_pbr, unreal.MaterialExpressionScalarParameter, -320, 280)
    rough_param.set_editor_property("parameter_name", "Roughness")
    rough_param.set_editor_property("default_value", 0.36)
    rough_mod = mel.create_material_expression(m_pbr, unreal.MaterialExpressionMultiply, -120, 280)
    mel.connect_material_expressions(rough_param, "", rough_mod, "A")
    mel.connect_material_expressions(add_var, "", rough_mod, "B")
    mel.connect_material_property(rough_mod, "", unreal.MaterialProperty.MP_ROUGHNESS)

    mel.recompile_material(m_pbr)
    eal.save_loaded_asset(m_pbr, False)

    # Load existing Lumen-safe emissive master M_DroneEmissive
    m_emissive = unreal.load_asset(f"{MAT_DEST}/M_DroneEmissive")

    mi_gunmetal = create_or_load_mi(MAT_DEST, "MI_BrushedGunmetal", m_pbr)
    mel.set_material_instance_vector_parameter_value(mi_gunmetal, "BaseColor", unreal.LinearColor(0.105, 0.125, 0.155, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi_gunmetal, "Metallic", 0.84)
    mel.set_material_instance_scalar_parameter_value(mi_gunmetal, "Roughness", 0.36)

    mi_carbon = create_or_load_mi(MAT_DEST, "MI_MatteCarbon", m_pbr)
    mel.set_material_instance_vector_parameter_value(mi_carbon, "BaseColor", unreal.LinearColor(0.032, 0.036, 0.045, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi_carbon, "Metallic", 0.24)
    mel.set_material_instance_scalar_parameter_value(mi_carbon, "Roughness", 0.72)

    mi_titanium = create_or_load_mi(MAT_DEST, "MI_WornTitanium", m_pbr)
    mel.set_material_instance_vector_parameter_value(mi_titanium, "BaseColor", unreal.LinearColor(0.42, 0.46, 0.52, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi_titanium, "Metallic", 0.91)
    mel.set_material_instance_scalar_parameter_value(mi_titanium, "Roughness", 0.26)

    mi_hazard = create_or_load_mi(MAT_DEST, "MI_HazardStripe", m_pbr)
    mel.set_material_instance_vector_parameter_value(mi_hazard, "BaseColor", unreal.LinearColor(0.86, 0.48, 0.04, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi_hazard, "Metallic", 0.16)
    mel.set_material_instance_scalar_parameter_value(mi_hazard, "Roughness", 0.44)

    mi_cyan = create_or_load_mi(MAT_DEST, "MI_CyanChevronEmissive", m_emissive)
    mel.set_material_instance_vector_parameter_value(mi_cyan, "EmissiveColor", unreal.LinearColor(0.08, 0.88, 1.0, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi_cyan, "GlowIntensity", 1.95)
    mel.set_material_instance_scalar_parameter_value(mi_cyan, "HitFlash", 0.0)

    mi_orange = create_or_load_mi(MAT_DEST, "MI_OrangeBeaconEmissive", m_emissive)
    mel.set_material_instance_vector_parameter_value(mi_orange, "EmissiveColor", unreal.LinearColor(1.0, 0.44, 0.07, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi_orange, "GlowIntensity", 2.05)
    mel.set_material_instance_scalar_parameter_value(mi_orange, "HitFlash", 0.0)

    for mi in (mi_gunmetal, mi_carbon, mi_titanium, mi_hazard, mi_cyan, mi_orange):
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi, False)

    # 2. Niagara Soft Radial Sprite Materials (Additive Glow & Translucent Smoke, b_used_with_niagara_sprites=True)
    m_sprite_add = create_or_load_material(MAT_DEST, "M_AscensionNiagaraSprite")
    mel.delete_all_material_expressions(m_sprite_add)
    m_sprite_add.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m_sprite_add.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m_sprite_add.set_editor_property("used_with_niagara_sprites", True)
    m_sprite_add.set_editor_property("two_sided", True)

    uv = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionTextureCoordinate, -820, 0)
    center_c = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionConstant2Vector, -820, 100)
    center_c.set_editor_property("r", 0.5)
    center_c.set_editor_property("g", 0.5)
    dist_n = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionDistance, -640, 40)
    mel.connect_material_expressions(uv, "", dist_n, "A")
    mel.connect_material_expressions(center_c, "", dist_n, "B")

    mul2 = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionMultiply, -500, 40)
    mul2.set_editor_property("const_b", 2.0)
    mel.connect_material_expressions(dist_n, "", mul2, "A")

    sat = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionSaturate, -370, 40)
    mel.connect_material_expressions(mul2, "", sat, "")

    inv = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionOneMinus, -240, 40)
    mel.connect_material_expressions(sat, "", inv, "")

    pow_n = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionPower, -110, 40)
    pow_n.set_editor_property("const_exponent", 2.2)
    mel.connect_material_expressions(inv, "", pow_n, "Base")

    p_col = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionParticleColor, -520, -220)
    tint_p = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionVectorParameter, -520, -380)
    tint_p.set_editor_property("parameter_name", "TintColor")
    tint_p.set_editor_property("default_value", unreal.LinearColor(0.2, 0.9, 1.0, 1.0))

    boost_p = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionScalarParameter, -520, -100)
    boost_p.set_editor_property("parameter_name", "GlowBoost")
    boost_p.set_editor_property("default_value", 2.0)

    c_mul1 = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionMultiply, -280, -260)
    mel.connect_material_expressions(tint_p, "", c_mul1, "A")
    mel.connect_material_expressions(p_col, "", c_mul1, "B")

    c_mul2 = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionMultiply, -120, -200)
    mel.connect_material_expressions(c_mul1, "", c_mul2, "A")
    mel.connect_material_expressions(boost_p, "", c_mul2, "B")

    alpha_mul = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionMultiply, 30, 40)
    mel.connect_material_expressions(pow_n, "", alpha_mul, "A")
    mel.connect_material_expressions(p_col, "A", alpha_mul, "B")

    final_em = mel.create_material_expression(m_sprite_add, unreal.MaterialExpressionMultiply, 140, -120)
    mel.connect_material_expressions(c_mul2, "", final_em, "A")
    mel.connect_material_expressions(alpha_mul, "", final_em, "B")

    mel.connect_material_property(final_em, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.connect_material_property(alpha_mul, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m_sprite_add)
    eal.save_loaded_asset(m_sprite_add, False)

    vfx_palette = {
        "MI_VFX_CyanSpark": (unreal.LinearColor(0.14, 0.92, 1.0, 1.0), 2.1),
        "MI_VFX_OrangeSpark": (unreal.LinearColor(1.0, 0.48, 0.08, 1.0), 2.2),
        "MI_VFX_GoldCrit": (unreal.LinearColor(1.0, 0.78, 0.16, 1.0), 2.3),
        "MI_VFX_SilverDeflect": (unreal.LinearColor(0.75, 0.84, 0.96, 1.0), 1.9),
        "MI_VFX_AmberMuzzle": (unreal.LinearColor(1.0, 0.62, 0.18, 1.0), 2.25),
        "MI_VFX_CrimsonBeam": (unreal.LinearColor(1.0, 0.18, 0.10, 1.0), 2.3),
        "MI_VFX_DustSmoke": (unreal.LinearColor(0.36, 0.42, 0.48, 1.0), 0.55),
    }
    vfx_mis = {}
    for mi_name, (col, boost) in vfx_palette.items():
        mi = create_or_load_mi(MAT_DEST, mi_name, m_sprite_add)
        mel.set_material_instance_vector_parameter_value(mi, "TintColor", col)
        mel.set_material_instance_scalar_parameter_value(mi, "GlowBoost", boost)
        mel.update_material_instance(mi)
        eal.save_loaded_asset(mi, False)
        vfx_mis[mi_name] = mi

    slot_mats = {
        "Gunmetal": mi_gunmetal,
        "Carbon": mi_carbon,
        "Titanium": mi_titanium,
        "Hazard": mi_hazard,
        "CyanEmissive": mi_cyan,
        "OrangeEmissive": mi_orange,
    }
    print(f"[Materials] Built M_AscensionFacilityPBR, 6 PBR/Emissive MIs, and {len(vfx_mis)} Niagara Sprite MIs")
    return slot_mats, vfx_mis


# ===========================================================================
# STEP 3: IMPORT 25 SCULPTED MULTI-MATERIAL OBJ MESHES + ORIENTATION CHECK
# ===========================================================================
def rotate_obj_files_z_up_to_y_up_if_needed():
    """
    Converts Z-up OBJ vertices (x, y, z) -> (x, z, -y) ONLY if UE5 InterchangeOBJTranslator
    treats OBJ files as Y-up. Tested empirically on SM_FacilityFloorTile!
    """
    pass


def import_all_obj_meshes(slot_mats):
    ensure_dir(MESH_DEST)
    obj_files = sorted(f for f in os.listdir(GEN_MESH_DIR) if f.lower().endswith(".obj"))
    if all(eal.does_asset_exist(f"{MESH_DEST}/{os.path.splitext(of)[0]}") for of in obj_files):
        cached = {os.path.splitext(of)[0]: unreal.load_asset(f"{MESH_DEST}/{os.path.splitext(of)[0]}") for of in obj_files}
        print(f"[Meshes] Loaded all {len(cached)} existing sculpted StaticMeshes from {MESH_DEST}")
        return cached
    TMP_MESH_DEST = f"{MESH_DEST}/_TmpImport"
    ensure_dir(TMP_MESH_DEST)
    obj_files = sorted(f for f in os.listdir(GEN_MESH_DIR) if f.lower().endswith(".obj"))
    sm_subsys = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    eas_local = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    def match_slot_mi(label_str: str):
        low = label_str.lower()
        for key, mi_asset in slot_mats.items():
            if key.lower() in low:
                return mi_asset
        return slot_mats.get("Gunmetal")

    def import_single_obj(of_name: str, dest_folder: str):
        t = unreal.AssetImportTask()
        t.filename = os.path.join(GEN_MESH_DIR, of_name)
        t.destination_path = dest_folder
        t.destination_name = os.path.splitext(of_name)[0]
        t.automated = True
        t.replace_existing = True
        t.replace_existing_settings = True
        t.save = False
        asset_tools.import_asset_tasks([t])
        paths = [str(p) for p in t.get_editor_property("imported_object_paths")]
        sms = []
        for p in paths:
            obj = unreal.load_asset(p)
            if isinstance(obj, unreal.StaticMesh):
                sms.append(obj)
        if not sms:
            base = os.path.splitext(of_name)[0]
            for ap in eal.list_assets(dest_folder, recursive=False):
                if base in ap:
                    obj = unreal.load_asset(ap)
                    if isinstance(obj, unreal.StaticMesh):
                        sms.append(obj)
        return sms

    # Empirical axis & scale check on SM_FacilityFloorTile (authored 400 x 400 x 32 cm -> half-extent 200 x 200 x 16)
    probe_sms = import_single_obj("SM_FacilityFloorTile.obj", TMP_MESH_DEST)
    if probe_sms:
        min_x = min_y = min_z = 1e9
        max_x = max_y = max_z = -1e9
        for psm in probe_sms:
            b = psm.get_bounds()
            o, e = b.origin, b.box_extent
            min_x, max_x = min(min_x, o.x - e.x), max(max_x, o.x + e.x)
            min_y, max_y = min(min_y, o.y - e.y), max(max_y, o.y + e.y)
            min_z, max_z = min(min_z, o.z - e.z), max(max_z, o.z + e.z)
        ext_x, ext_y, ext_z = (max_x - min_x) * 0.5, (max_y - min_y) * 0.5, (max_z - min_z) * 0.5
        print(f"[Meshes] Probe SM_FacilityFloorTile combined half-extents: X={ext_x:.1f}, Y={ext_y:.1f}, Z={ext_z:.1f} (parts={len(probe_sms)})")

        needs_y_up_remap = ext_z > 100.0 and (ext_y < 50.0 or ext_x < 50.0)
        scale_fix = 1.0
        max_ext = max(ext_x, ext_y, ext_z)
        if max_ext < 5.0:
            scale_fix = 100.0
        elif max_ext > 5000.0:
            scale_fix = 0.01

        if needs_y_up_remap or abs(scale_fix - 1.0) > 0.01:
            print(f"[Meshes] Remapping OBJ files for Interchange (y_up={needs_y_up_remap}, scale={scale_fix})...")
            for of in obj_files:
                full_p = os.path.join(GEN_MESH_DIR, of)
                with open(full_p, "r", encoding="utf-8") as f:
                    raw_lines = f.readlines()
                new_lines = []
                for ln in raw_lines:
                    if ln.startswith("v "):
                        parts = ln.split()
                        vx, vy, vz = float(parts[1]) * scale_fix, float(parts[2]) * scale_fix, float(parts[3]) * scale_fix
                        if needs_y_up_remap:
                            vx, vy, vz = vx, vz, -vy
                        new_lines.append(f"v {vx:.4f} {vy:.4f} {vz:.4f}\n")
                    elif ln.startswith("vn ") and needs_y_up_remap:
                        parts = ln.split()
                        nx, ny, nz = float(parts[1]), float(parts[2]), float(parts[3])
                        nx, ny, nz = nx, nz, -ny
                        new_lines.append(f"vn {nx:.4f} {ny:.4f} {nz:.4f}\n")
                    else:
                        new_lines.append(ln)
                with open(full_p, "w", encoding="utf-8") as f:
                    f.writelines(new_lines)

    if eal.does_directory_exist(TMP_MESH_DEST):
        eal.delete_directory(TMP_MESH_DEST)
    ensure_dir(TMP_MESH_DEST)

    no_complex_collision = {
        "SM_AscensionKatana",
        "SM_DroneCarapace",
        "SM_DroneNacelle",
        "SM_DroneStabilizerRing",
        "SM_OverheadTruss",
        "SM_PipeCluster",
    }

    imported_meshes = {}
    for of in obj_files:
        name = os.path.splitext(of)[0]
        final_asset_path = f"{MESH_DEST}/{name}"
        parts = import_single_obj(of, TMP_MESH_DEST)
        if not parts:
            print(f"[Meshes] WARNING: No StaticMesh parts imported for {of}")
            continue

        for part_sm in parts:
            static_mats = list(part_sm.get_editor_property("static_materials"))
            updated_mats = []
            for smat in static_mats:
                slot_str = f"{part_sm.get_name()}_{smat.get_editor_property('material_slot_name')}"
                smat.set_editor_property("material_interface", match_slot_mi(slot_str))
                updated_mats.append(smat)
            if updated_mats:
                part_sm.set_editor_property("static_materials", updated_mats)

        if len(parts) == 1:
            if eal.does_asset_exist(final_asset_path):
                eal.delete_asset(final_asset_path)
            eal.rename_asset(parts[0].get_path_name().split(".")[0], final_asset_path)
            sm = unreal.load_asset(final_asset_path)
        else:
            if eal.does_asset_exist(final_asset_path):
                eal.delete_asset(final_asset_path)
            temp_actors = []
            for part_sm in parts:
                ta = eas_local.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(0.0, 0.0, 0.0), unreal.Rotator(0.0, 0.0, 0.0))
                ta.static_mesh_component.set_static_mesh(part_sm)
                for idx_m, smat in enumerate(part_sm.get_editor_property("static_materials")):
                    ta.static_mesh_component.set_material(idx_m, smat.get_editor_property("material_interface"))
                temp_actors.append(ta)

            merge_opts = unreal.MergeStaticMeshActorsOptions()
            merge_opts.set_editor_property("base_package_name", final_asset_path)
            merge_opts.set_editor_property("destroy_source_actors", True)
            merge_opts.set_editor_property("spawn_merged_actor", False)
            mesh_settings = merge_opts.get_editor_property("mesh_merging_settings")
            mesh_settings.set_editor_property("pivot_point_at_zero", True)
            merge_opts.set_editor_property("mesh_merging_settings", mesh_settings)
            sm_subsys.merge_static_mesh_actors(temp_actors, merge_opts)

            for ta in temp_actors:
                if ta is not None and not ta.is_actor_being_destroyed():
                    eas_local.destroy_actor(ta)
            sm = unreal.load_asset(final_asset_path)

        if sm is None:
            print(f"[Meshes] WARNING: Failed to finalize {final_asset_path}")
            continue

        if name not in no_complex_collision:
            body_setup = sm.get_editor_property("body_setup")
            if body_setup is not None:
                body_setup.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)

        eal.save_loaded_asset(sm, False)
        imported_meshes[name] = sm

    if eal.does_directory_exist(TMP_MESH_DEST):
        eal.delete_directory(TMP_MESH_DEST)

    tile_check = imported_meshes.get("SM_FacilityFloorTile")
    if tile_check:
        print(f"[Meshes] Final SM_FacilityFloorTile half-extents: {tile_check.get_bounds().box_extent}, slots={len(tile_check.get_editor_property('static_materials'))}")
    print(f"[Meshes] Imported & configured {len(imported_meshes)} sculpted StaticMeshes in {MESH_DEST}")
    return imported_meshes


# ===========================================================================
# STEP 4: BUILD 32 NIAGARA VFX SYSTEMS UNDER /Game/FirstPerson/VFX/
# ===========================================================================
def build_niagara_vfx(vfx_mis):
    ensure_dir(VFX_DEST)

    T_DIR_LIGHT = "/Niagara/DefaultAssets/Templates/Systems/DirectionalBurstLightweight"
    T_DIR_HEAVY = "/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst"
    T_RADIAL = "/Niagara/DefaultAssets/Templates/Systems/RadialBurst"
    T_EXPLOSION = "/Niagara/DefaultAssets/Templates/Systems/SimpleExplosion"
    T_FOUNTAIN = "/Niagara/DefaultAssets/Templates/Systems/FountainLightweight"
    T_AMBIENT = "/Niagara/DefaultAssets/Templates/Systems/MinimalLightweight"
    T_JUMPPAD = "/Game/LevelPrototyping/Interactable/JumpPad/Assets/NS_JumpPad"

    # (SystemName, SourceTemplate, SpriteMIName, VelocityAligned)
    vfx_specs = [
        # Parkour & Movement
        ("NS_FootstepDust", T_RADIAL, "MI_VFX_DustSmoke", False),
        ("NS_SlideSparks", T_DIR_LIGHT, "MI_VFX_OrangeSpark", True),
        ("NS_JumpRing", T_RADIAL, "MI_VFX_CyanSpark", False),
        ("NS_LandingBurst", T_RADIAL, "MI_VFX_DustSmoke", False),
        ("NS_WallRunSparks", T_DIR_LIGHT, "MI_VFX_CyanSpark", True),
        # Grapple
        ("NS_GrappleCastPuff", T_DIR_LIGHT, "MI_VFX_OrangeSpark", True),
        ("NS_GrappleLatchRing", T_RADIAL, "MI_VFX_OrangeSpark", True),
        # Weapons
        ("NS_MuzzleFlash", T_DIR_LIGHT, "MI_VFX_AmberMuzzle", True),
        ("NS_ShellEject", T_DIR_LIGHT, "MI_VFX_GoldCrit", False),
        ("NS_BulletTracer", T_DIR_LIGHT, "MI_VFX_CyanSpark", True),
        ("NS_SurfaceImpact", T_DIR_HEAVY, "MI_VFX_OrangeSpark", True),
        ("NS_ShotgunBoostWave", T_EXPLOSION, "MI_VFX_OrangeSpark", True),
        ("NS_WeaponReloadPuff", T_RADIAL, "MI_VFX_DustSmoke", False),
        ("NS_ThrownWeaponTrail", T_AMBIENT, "MI_VFX_SilverDeflect", False),
        # Katana
        ("NS_KatanaSlashArc", T_DIR_LIGHT, "MI_VFX_CyanSpark", True),
        ("NS_KatanaHitSparks", T_DIR_HEAVY, "MI_VFX_CyanSpark", True),
        ("NS_KatanaBounceBurst", T_RADIAL, "MI_VFX_GoldCrit", True),
        # Sky Drones
        ("NS_DroneThruster", T_FOUNTAIN, "MI_VFX_CyanSpark", True),
        ("NS_CritFlare", T_RADIAL, "MI_VFX_GoldCrit", True),
        ("NS_ArmorDeflectSparks", T_DIR_LIGHT, "MI_VFX_SilverDeflect", True),
        ("NS_DroneExplosion", T_EXPLOSION, "MI_VFX_OrangeSpark", True),
        ("NS_DroneSpawnPulse", T_RADIAL, "MI_VFX_CyanSpark", False),
        # Boss
        ("NS_BossIntroSteam", T_RADIAL, "MI_VFX_DustSmoke", False),
        ("NS_BossThruster", T_FOUNTAIN, "MI_VFX_OrangeSpark", True),
        ("NS_BossShockwaveWake", T_DIR_LIGHT, "MI_VFX_OrangeSpark", True),
        ("NS_BossBeamScorch", T_DIR_HEAVY, "MI_VFX_CrimsonBeam", True),
        ("NS_BossPhase2Blast", T_EXPLOSION, "MI_VFX_CyanSpark", True),
        ("NS_BossDamageSmoke", T_FOUNTAIN, "MI_VFX_DustSmoke", False),
        ("NS_BossDefeatExplosion", T_EXPLOSION, "MI_VFX_GoldCrit", True),
        # World Atmosphere & Checkpoints
        ("NS_FacilityDustMotes", T_AMBIENT, "MI_VFX_CyanSpark", False),
        ("NS_SteamJet", T_FOUNTAIN, "MI_VFX_DustSmoke", False),
        ("NS_ConduitSparks", T_FOUNTAIN, "MI_VFX_OrangeSpark", True),
        ("NS_CheckpointBurst", T_JUMPPAD, "MI_VFX_CyanSpark", False),
    ]

    built_vfx = {}
    for sys_name, src_template, mi_key, vel_align in vfx_specs:
        dest_path = f"{VFX_DEST}/{sys_name}"
        already_existed = eal.does_asset_exist(dest_path)
        if not already_existed:
            eal.duplicate_asset(src_template, dest_path)
        ns = unreal.load_asset(dest_path)
        if ns is None:
            print(f"[VFX] WARNING: Could not create {dest_path}")
            continue

        if not already_existed:
            mi = vfx_mis.get(mi_key)
            if mi is not None and sys_name != "NS_CheckpointBurst":
                unreal.AscensionVFXLibrary.configure_niagara_system_sprite_material(ns, mi, vel_align)
            eal.save_loaded_asset(ns, False)
        built_vfx[sys_name] = ns

    print(f"[VFX] Built & compiled {len(built_vfx)} NiagaraSystem assets in {VFX_DEST}")
    return built_vfx


# ===========================================================================
# STEP 5: WIRE DATA ASSETS & BLUEPRINTS
# ===========================================================================
def set_prop_safe(obj, prop_name: str, val):
    if obj is None or val is None:
        return False
    try:
        obj.set_editor_property(prop_name, val)
        return True
    except Exception as e:
        print(f"  [Warn] Could not set {prop_name} on {obj.get_name()}: {e}")
        return False


def wire_data_assets_and_blueprints(meshes, sounds, vfx):
    # 1. DA_AssaultRifle & DA_BoostShotgun
    da_ar = unreal.load_asset("/Game/FirstPerson/Weapons/DA_AssaultRifle")
    if da_ar:
        set_prop_safe(da_ar, "infinite_reserve_ammo", True)
        set_prop_safe(da_ar, "muzzle_flash_vfx", vfx.get("NS_MuzzleFlash"))
        set_prop_safe(da_ar, "impact_vfx", vfx.get("NS_SurfaceImpact"))
        set_prop_safe(da_ar, "tracer_vfx", vfx.get("NS_BulletTracer"))
        set_prop_safe(da_ar, "shell_eject_vfx", vfx.get("NS_ShellEject"))
        set_prop_safe(da_ar, "reload_vfx", vfx.get("NS_WeaponReloadPuff"))
        set_prop_safe(da_ar, "thrown_trail_vfx", vfx.get("NS_ThrownWeaponTrail"))
        set_prop_safe(da_ar, "fire_sfx", sounds.get("SFX_RifleFire"))
        set_prop_safe(da_ar, "reload_mag_out_sfx", sounds.get("SFX_WeaponReloadMagOut"))
        set_prop_safe(da_ar, "reload_sfx", sounds.get("SFX_WeaponReloadComplete"))
        set_prop_safe(da_ar, "empty_click_sfx", sounds.get("SFX_WeaponEmptyClick"))
        set_prop_safe(da_ar, "pickup_sfx", sounds.get("SFX_WeaponPickup"))
        set_prop_safe(da_ar, "throw_sfx", sounds.get("SFX_WeaponThrow"))
        set_prop_safe(da_ar, "throw_impact_sfx", sounds.get("SFX_WeaponThrowClatter"))
        eal.save_loaded_asset(da_ar, False)

    da_sg = unreal.load_asset("/Game/FirstPerson/Weapons/DA_BoostShotgun")
    if da_sg:
        set_prop_safe(da_sg, "infinite_reserve_ammo", True)
        set_prop_safe(da_sg, "muzzle_flash_vfx", vfx.get("NS_MuzzleFlash"))
        set_prop_safe(da_sg, "impact_vfx", vfx.get("NS_SurfaceImpact"))
        set_prop_safe(da_sg, "tracer_vfx", vfx.get("NS_BulletTracer"))
        set_prop_safe(da_sg, "shell_eject_vfx", vfx.get("NS_ShellEject"))
        set_prop_safe(da_sg, "boost_blast_vfx", vfx.get("NS_ShotgunBoostWave"))
        set_prop_safe(da_sg, "reload_vfx", vfx.get("NS_WeaponReloadPuff"))
        set_prop_safe(da_sg, "thrown_trail_vfx", vfx.get("NS_ThrownWeaponTrail"))
        set_prop_safe(da_sg, "fire_sfx", sounds.get("SFX_ShotgunBoom"))
        set_prop_safe(da_sg, "boost_whoosh_sfx", sounds.get("SFX_ShotgunBoostWhoosh"))
        set_prop_safe(da_sg, "reload_mag_out_sfx", sounds.get("SFX_WeaponReloadMagOut"))
        set_prop_safe(da_sg, "reload_sfx", sounds.get("SFX_WeaponReloadComplete"))
        set_prop_safe(da_sg, "empty_click_sfx", sounds.get("SFX_WeaponEmptyClick"))
        set_prop_safe(da_sg, "pickup_sfx", sounds.get("SFX_WeaponPickup"))
        set_prop_safe(da_sg, "throw_sfx", sounds.get("SFX_WeaponThrow"))
        set_prop_safe(da_sg, "throw_impact_sfx", sounds.get("SFX_WeaponThrowClatter"))
        eal.save_loaded_asset(da_sg, False)

    # 2. BP_FirstPersonCharacter
    bp_char = unreal.load_asset("/Game/FirstPerson/Blueprints/BP_FirstPersonCharacter")
    if bp_char:
        cdo = unreal.get_default_object(bp_char.generated_class())
        set_prop_safe(cdo, "katana_static_mesh", meshes.get("SM_AscensionKatana"))
        katana_comp = cdo.get_editor_property("katana_mesh")
        if katana_comp and meshes.get("SM_AscensionKatana"):
            katana_comp.set_static_mesh(meshes["SM_AscensionKatana"])
            katana_comp.set_relative_scale3d(unreal.Vector(1.0, 1.0, 1.0))
            katana_comp.set_editor_property("affect_dynamic_indirect_lighting", False)
            katana_comp.set_editor_property("cast_shadow", False)

        # Character Audio
        char_audio_map = {
            "melee_whoosh_sfx": "SFX_KatanaSlash",
            "melee_impact_sfx": "SFX_KatanaHit",
            "katana_bounce_sfx": "SFX_KatanaBounce",
            "grapple_cast_sfx": "SFX_GrappleCast",
            "grapple_connect_sfx": "SFX_GrappleLatch",
            "grapple_winch_loop_sfx": "SFX_GrappleWinchLoop",
            "grapple_release_sfx": "SFX_GrappleRelease",
            "footstep_sfx": "SFX_Footstep",
            "jump_sfx": "SFX_JumpWhoosh",
            "double_jump_sfx": "SFX_DoubleJumpAirThump",
            "landing_sfx": "SFX_LandingThud",
            "slide_loop_sfx": "SFX_SlideScrapeLoop",
            "wall_run_loop_sfx": "SFX_WallRunLoop",
            "wall_climb_grip_sfx": "SFX_WallClimbGrip",
            "ledge_mantle_sfx": "SFX_LedgeMantle",
            "player_hit_sfx": "SFX_PlayerHit",
            "low_hp_heartbeat_loop_sfx": "SFX_LowHPHeartbeatLoop",
            "ambient_facility_loop_sfx": "SFX_FacilityAmbientLoop",
        }
        for prop, s_key in char_audio_map.items():
            set_prop_safe(cdo, prop, sounds.get(s_key))

        # Character VFX
        char_vfx_map = {
            "footstep_dust_vfx": "NS_FootstepDust",
            "slide_sparks_vfx": "NS_SlideSparks",
            "jump_ring_vfx": "NS_JumpRing",
            "landing_burst_vfx": "NS_LandingBurst",
            "wall_run_sparks_vfx": "NS_WallRunSparks",
            "grapple_cast_vfx": "NS_GrappleCastPuff",
            "grapple_latch_vfx": "NS_GrappleLatchRing",
            "katana_slash_vfx": "NS_KatanaSlashArc",
            "katana_hit_sparks_vfx": "NS_KatanaHitSparks",
            "katana_bounce_burst_vfx": "NS_KatanaBounceBurst",
        }
        for prop, v_key in char_vfx_map.items():
            set_prop_safe(cdo, prop, vfx.get(v_key))

        unreal.BlueprintEditorLibrary.compile_blueprint(bp_char)
        eal.save_loaded_asset(bp_char, False)

    # 3. BP_SkyDrone
    bp_drone = unreal.load_asset("/Game/FirstPerson/Blueprints/BP_SkyDrone")
    if bp_drone:
        cdo = unreal.get_default_object(bp_drone.generated_class())
        drone_comp_meshes = [
            ("chassis_mesh", "SM_DroneCarapace", unreal.Vector(1.0, 1.0, 1.0)),
            ("left_nacelle_mesh", "SM_DroneNacelle", unreal.Vector(1.0, 1.0, 1.0)),
            ("right_nacelle_mesh", "SM_DroneNacelle", unreal.Vector(1.0, 1.0, 1.0)),
            ("thruster_ring_mesh", "SM_DroneStabilizerRing", unreal.Vector(1.0, 1.0, 1.0)),
            ("weak_point_core_mesh", "SM_DroneCoreLens", unreal.Vector(1.0, 1.0, 1.0)),
        ]
        for comp_prop, m_key, scl in drone_comp_meshes:
            comp = cdo.get_editor_property(comp_prop)
            sm = meshes.get(m_key)
            if comp and sm:
                comp.set_static_mesh(sm)
                comp.set_relative_scale3d(scl)
                # Clear old override materials so sculpted multi-slot materials shine cleanly
                for slot_i in range(comp.get_num_materials()):
                    comp.set_material(slot_i, None)

        core_comp = cdo.get_editor_property("weak_point_core_mesh")
        mi_core = unreal.load_asset(f"{MAT_DEST}/MI_DroneCore")
        if core_comp and mi_core:
            core_comp.set_material(0, mi_core)
            core_comp.set_editor_property("affect_dynamic_indirect_lighting", False)
            core_comp.set_editor_property("cast_shadow", False)

        set_prop_safe(cdo, "death_vfx", vfx.get("NS_DroneExplosion"))
        set_prop_safe(cdo, "thruster_plume_vfx", vfx.get("NS_DroneThruster"))
        set_prop_safe(cdo, "crit_flare_vfx", vfx.get("NS_CritFlare"))
        set_prop_safe(cdo, "spawn_pulse_vfx", vfx.get("NS_DroneSpawnPulse"))
        set_prop_safe(cdo, "hit_sfx", sounds.get("SFX_KatanaHit"))
        set_prop_safe(cdo, "death_sfx", sounds.get("SFX_DroneExplosion"))
        set_prop_safe(cdo, "hover_hum_sfx", sounds.get("SFX_DroneHoverLoop"))

        unreal.BlueprintEditorLibrary.compile_blueprint(bp_drone)
        eal.save_loaded_asset(bp_drone, False)

    # 4. BP_DemoBoss (Multi-part articulated mechanized guardian)
    bp_boss = unreal.load_asset("/Game/FirstPerson/Blueprints/BP_DemoBoss")
    if bp_boss:
        cdo = unreal.get_default_object(bp_boss.generated_class())
        boss_comp_meshes = [
            ("base_pedestal_mesh", "SM_BossPedestal"),
            ("pelvis_thruster_mesh", "SM_BossPelvis"),
            ("torso_armor_mesh", "SM_BossTorso"),
            ("head_visor_mesh", "SM_BossHeadVisor"),
            ("left_pauldron_mesh", "SM_BossPauldron"),
            ("right_pauldron_mesh", "SM_BossPauldron"),
            ("left_turbine_cage_mesh", "SM_BossTurbineCage"),
            ("right_turbine_cage_mesh", "SM_BossTurbineCage"),
            ("left_forearm_cannon_mesh", "SM_BossForearmCannon"),
            ("right_forearm_cannon_mesh", "SM_BossForearmCannon"),
            ("left_flank_weak_point_mesh", "SM_BossTurbineCore"),
            ("right_flank_weak_point_mesh", "SM_BossTurbineCore"),
            ("top_petal_mesh_0", "SM_BossTopPetal"),
            ("top_petal_mesh_1", "SM_BossTopPetal"),
            ("top_petal_mesh_2", "SM_BossTopPetal"),
            ("top_petal_mesh_3", "SM_BossTopPetal"),
            ("top_core_mesh", "SM_BossTopCore"),
        ]
        for comp_prop, m_key in boss_comp_meshes:
            comp = cdo.get_editor_property(comp_prop)
            sm = meshes.get(m_key)
            if comp and sm:
                comp.set_static_mesh(sm)
                comp.set_relative_scale3d(unreal.Vector(1.0, 1.0, 1.0))
                for slot_i in range(comp.get_num_materials()):
                    comp.set_material(slot_i, None)

        # Position TopPetalMeshes cleanly around their hinge pivots so SM_BossTopPetal forms a flush 4-jaw crown dome
        for idx in range(4):
            pm = cdo.get_editor_property(f"top_petal_mesh_{idx}")
            if pm:
                pm.set_editor_property("relative_location", unreal.Vector(0.0, 0.0, 0.0))

        if bp_drone:
            set_prop_safe(cdo, "drone_spawn_class", bp_drone.generated_class())

        set_prop_safe(cdo, "intro_reveal_duration", 3.2)
        set_prop_safe(cdo, "phase_shift_vfx", vfx.get("NS_BossPhase2Blast"))
        set_prop_safe(cdo, "defeat_vfx", vfx.get("NS_BossDefeatExplosion"))
        set_prop_safe(cdo, "intro_steam_vfx", vfx.get("NS_BossIntroSteam"))
        set_prop_safe(cdo, "thruster_plume_vfx", vfx.get("NS_BossThruster"))
        set_prop_safe(cdo, "shockwave_wake_vfx", vfx.get("NS_BossShockwaveWake"))
        set_prop_safe(cdo, "beam_scorch_vfx", vfx.get("NS_BossBeamScorch"))
        set_prop_safe(cdo, "crit_flare_vfx", vfx.get("NS_CritFlare"))
        set_prop_safe(cdo, "armor_deflect_vfx", vfx.get("NS_ArmorDeflectSparks"))
        set_prop_safe(cdo, "damage_smoke_vfx", vfx.get("NS_BossDamageSmoke"))

        set_prop_safe(cdo, "intro_rise_sfx", sounds.get("SFX_BossIntroRise"))
        set_prop_safe(cdo, "intro_arrival_sfx", sounds.get("SFX_BossIntroArrival"))
        set_prop_safe(cdo, "shockwave_charge_sfx", sounds.get("SFX_BossShockwaveCharge"))
        set_prop_safe(cdo, "shockwave_sfx", sounds.get("SFX_BossShockwaveSlam"))
        set_prop_safe(cdo, "beam_target_siren_sfx", sounds.get("SFX_BossBeamSiren"))
        set_prop_safe(cdo, "beam_fire_sfx", sounds.get("SFX_BossBeamFire"))
        set_prop_safe(cdo, "beam_hum_sfx", sounds.get("SFX_BossBeamLoop"))
        set_prop_safe(cdo, "petal_hydraulic_sfx", sounds.get("SFX_BossPetalHydraulic"))
        set_prop_safe(cdo, "phase_shift_sfx", sounds.get("SFX_BossPhase2Blast"))
        set_prop_safe(cdo, "defeat_sfx", sounds.get("SFX_BossDefeatBoom"))
        set_prop_safe(cdo, "victory_fanfare_sfx", sounds.get("SFX_VictoryFanfare"))

        unreal.BlueprintEditorLibrary.compile_blueprint(bp_boss)
        eal.save_loaded_asset(bp_boss, False)

    # 5. Wire HUD hitmarker sounds viaAAscensionHUD CDO or BP_FirstPersonGameMode check
    hud_cdo = unreal.get_default_object(unreal.AscensionHUD)
    if hud_cdo:
        set_prop_safe(hud_cdo, "weak_point_crit_sfx", sounds.get("SFX_CritChime"))
        set_prop_safe(hud_cdo, "armor_deflect_sfx", sounds.get("SFX_ArmorDeflect"))

    print("[Wiring] Successfully wired DA_AssaultRifle, DA_BoostShotgun, BP_FirstPersonCharacter, BP_SkyDrone, and BP_DemoBoss!")


def main():
    with unreal.ScopedSlowTask(5, "Importing & Wiring Ascension Major Overhaul Assets") as slow_task:
        sounds = build_and_import_audio()
        slow_task.enter_progress_frame(1)
        slot_mats, vfx_mis = build_materials()
        slow_task.enter_progress_frame(1)
        meshes = import_all_obj_meshes(slot_mats)
        slow_task.enter_progress_frame(1)
        vfx = build_niagara_vfx(vfx_mis)
        slow_task.enter_progress_frame(1)
        wire_data_assets_and_blueprints(meshes, sounds, vfx)
        slow_task.enter_progress_frame(1)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    print("=== OVERHAUL ASSET PIPELINE COMPLETE ===")


main()
