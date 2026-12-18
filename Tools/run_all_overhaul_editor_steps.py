"""
Master UE 5.8 Editor Python runner executing:
  1. Tools/import_and_wire_overhaul_assets.py (Audio, PBR Materials, 25 Sculpted OBJ Meshes, 33 Niagara VFX, Blueprints & DataAssets)
  2. Load /Game/FirstPerson/Lvl_FirstPerson & run Tools/build_10zone_demo_course.py (Grand 10-Zone Tutorial-First Facility + Colossal Boss Arena)
  3. Headless-safe MAP CHECKDEP NOCLEARLOG + Tools/audit_overhaul_pass.py
  4. Full package & map save
"""

import os
import traceback
import unreal

TOOLS_DIR = os.path.dirname(os.path.abspath(__file__))


def exec_script(filename: str):
    path = os.path.join(TOOLS_DIR, filename)
    print(f"\n==================== EXECUTING {filename} ====================")
    with open(path, "r", encoding="utf-8") as f:
        code = compile(f.read(), path, "exec")
    exec(code, {"__file__": path, "__name__": "__main__"})


def main():
    try:
        exec_script("import_and_wire_overhaul_assets.py")

        print("\n==================== LOADING /Game/FirstPerson/Lvl_FirstPerson ====================")
        unreal.EditorLoadingAndSavingUtils.load_map("/Game/FirstPerson/Lvl_FirstPerson")

        exec_script("build_10zone_demo_course.py")

        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        if world:
            unreal.SystemLibrary.execute_console_command(world, "MAP CHECKDEP NOCLEARLOG")

        exec_script("audit_overhaul_pass.py")

        saved = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
        print(f"\n==================== ALL OVERHAUL EDITOR STEPS SUCCEEDED (saved={saved}) ====================")
    except Exception as exc:
        print("\n[FATAL OVERHAUL PYTHON ERROR]")
        traceback.print_exc()
        raise


main()
