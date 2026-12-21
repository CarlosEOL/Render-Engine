"""Local stdio MCP tools for the Blender fleet art. Run in the repository root.
Set BLENDER to the path to Blender. No network listener or arbitrary script input.
"""
import json
import os
from pathlib import Path
import subprocess
import sys

TOOLS = {"ride": "Render the Wayfarer lift route",
         "habitat": "Inspect the Endurance pressure spoke, crew quarters and yacht lifts",
         "lift-clearance": "Check the moving elevator meshes against the flight deck, hub and cabins",
         "airlock-seams": "Test the exported pressure boundaries including the floor hatches",
         "airlocks": "Render the flight line and pressure door study from the current C++ meshes",
         "wayfarer": "Render the parking transfer and stern blast door",
         "yachts": "Render the three-deck fleet and salons",
         "ring": "Render the rotating deck from the transfer bay",
         "skins": "Render the five exported enamel finishes",
         "seams": "Check the closed hulls for rays that escape their cabins",
         "butterfly": "Bake and render the decorative butterfly inventory mesh",
         "animation": "Animate the paired hulls and airlock",
         "hulls": "Render exterior studies",
         "hull-reflections": "Export the detailed Nocturne bow and Cirrus wing, check normals and render Cycles reflections",
         "catalog": "Render individual inventory items and ship turntables",
         "players": "Render the five player models",
         "crew": "Bake simplified, articulated player suits",
         "bake": "Bake the airlock and inventory from build/dock/pickups.txt",
         "preview": "Render the fleet showcase with the baked geometry"}


def respond(method, params):
    if method == "initialize":
        return {"protocolVersion": "2024-11-05", "capabilities": {"tools": {}},
                "serverInfo": {"name": "fleet-blender", "version": "1.0"}}
    if method == "ping":
        return {}
    if method == "tools/list":
        return {"tools": [{"name": k, "description": v,
                           "inputSchema": {"type": "object", "properties": {}, "additionalProperties": False}}
                          for k, v in TOOLS.items()]}
    if method != "tools/call" or params.get("name") not in TOOLS or params.get("arguments"):
        raise ValueError("Unknown method or invalid arguments")
    name = params["name"]
    folder = Path("build/dock")
    folder.mkdir(exist_ok=True, parents=True)
    log = folder / (name + ".log")
    script = Path(__file__).with_name("FleetArt.py")
    with log.open("w") as f:
        rc = 0
        if name == "hull-reflections":
            script = script.with_name("FleetReflections.py")
            rc = subprocess.call(["cmd.exe", "/d", "/c", r"tools\ExportReflections.cmd"],
                                 stdout=f, stderr=subprocess.STDOUT)
        if not rc:
            rc = subprocess.call([os.getenv("BLENDER", "blender"), "--background", "--factory-startup",
                                  "--python-exit-code", "1", "--python", str(script), "--", name],
                                 stdout=f, stderr=subprocess.STDOUT)
    return {"isError": bool(rc), "content": [{"type": "text", "text": log.read_text(errors="replace")[-850:]}]}


for line in sys.stdin:
    req = {}
    try:
        req = json.loads(line)
        if "id" not in req:
            continue
        result = {"result": respond(req["method"], req.get("params", {}))}
    except (ValueError, KeyError, OSError) as exc:
        result = {"error": {"code": -32602, "message": str(exc)}}
    print(json.dumps({"jsonrpc": "2.0", "id": req.get("id"), **result}), flush=True)
