"""Remote Python bridge for the running Unreal Editor instance of Ascension."""

from __future__ import annotations

import argparse
import os
import sys
import time

UE_PYTHON_DIR = (
    r"C:\Program Files\Epic Games\UE_5.8\Engine\Plugins\Experimental"
    r"\PythonScriptPlugin\Content\Python"
)
if UE_PYTHON_DIR not in sys.path:
    sys.path.insert(0, UE_PYTHON_DIR)

import remote_execution  # noqa: E402


def find_ascension_node(
    remote: remote_execution.RemoteExecution,
    project_name: str,
    timeout_sec: float,
) -> dict | None:
    """Poll UE remote execution broadcast nodes until the target project responds."""
    deadline = time.monotonic() + max(0.5, timeout_sec)
    while time.monotonic() < deadline:
        nodes = remote.remote_nodes
        for node in nodes:
            if node.get("project_name", "").lower() == project_name.lower():
                return node
        if nodes and not project_name:
            return nodes[0]
        time.sleep(0.25)
    return None


def print_result(result: dict) -> int:
    """Print output entries from Unreal remote execution and return an exit code."""
    for entry in result.get("output", []):
        kind = entry.get("type", "Info")
        text = entry.get("output", "").rstrip("\r\n")
        if text:
            stream = sys.stderr if kind == "Error" else sys.stdout
            print(f"[{kind}] {text}", file=stream)
    ret = result.get("result")
    if ret not in (None, "", "None"):
        print(f"[Result] {ret}")
    return 0 if result.get("success", False) else 1


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--project", default="Ascension", help="Target UE project name")
    parser.add_argument("--timeout", type=float, default=8.0, help="Discovery timeout (seconds)")

    action = parser.add_mutually_exclusive_group(required=True)
    action.add_argument("--ping", action="store_true", help="Check live editor connection")
    action.add_argument("--save", action="store_true", help="Save all dirty map and content packages")
    action.add_argument("--live-compile", action="store_true", help="Run LiveCoding.CompileSync in editor")
    action.add_argument("--save-and-quit", action="store_true", help="Save dirty packages and quit editor")
    action.add_argument("--code", help="Inline Python code to execute inside the live editor")
    action.add_argument("--file", help="Path to a Python script to execute inside the live editor")

    args = parser.parse_args()

    remote = remote_execution.RemoteExecution()
    remote.start()
    try:
        node = find_ascension_node(remote, args.project, args.timeout)
        if not node:
            print(
                f"No running Unreal Editor node found for project '{args.project}' "
                f"within {args.timeout:.1f}s.",
                file=sys.stderr,
            )
            return 2

        if args.ping:
            print(
                f"Connected: project={node.get('project_name')} "
                f"version={node.get('engine_version')} "
                f"root={node.get('project_root')}"
            )
            return 0

        remote.open_command_connection(node["node_id"])

        if args.save:
            script = (
                "import unreal\n"
                "ok = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)\n"
                "print('save_dirty_packages:', ok)\n"
            )
        elif args.live_compile:
            script = (
                "import unreal\n"
                "unreal.SystemLibrary.execute_console_command(None, 'LiveCoding.CompileSync')\n"
                "print('LiveCoding.CompileSync finished')\n"
            )
        elif args.save_and_quit:
            script = (
                "import unreal\n"
                "ok = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)\n"
                "print('save_dirty_packages:', ok)\n"
                "unreal.SystemLibrary.quit_editor()\n"
            )
        elif args.code is not None:
            script = args.code
        else:
            if not os.path.isfile(args.file):
                print(f"Script file not found: {args.file}", file=sys.stderr)
                return 3
            with open(args.file, "r", encoding="utf-8") as handle:
                script = handle.read()

        result = remote.run_command(
            script,
            unattended=True,
            exec_mode=remote_execution.MODE_EXEC_FILE,
            raise_on_failure=False,
        )
        return print_result(result)
    finally:
        remote.stop()


if __name__ == "__main__":
    raise SystemExit(main())
