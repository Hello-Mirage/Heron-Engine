#!/usr/bin/env node
import http from "node:http";
import readline from "node:readline";
import { spawn } from "node:child_process";
import path from "node:path";
import { fileURLToPath } from "node:url";

const __dirname = path.dirname(fileURLToPath(import.meta.url));
const ENGINE_ROOT = path.resolve(__dirname, "..");
const BRIDGE_HOST = process.env.HERON_BRIDGE_HOST || "127.0.0.1";
const BRIDGE_PORT = Number(process.env.HERON_BRIDGE_PORT || 45123);

function callBridge(method, reqPath, body = null) {
  return new Promise((resolve, reject) => {
    const payload = body ? JSON.stringify(body) : null;
    const req = http.request(
      {
        hostname: BRIDGE_HOST,
        port: BRIDGE_PORT,
        path: reqPath,
        method,
        headers: payload
          ? {
              "Content-Type": "application/json",
              "Content-Length": Buffer.byteLength(payload),
            }
          : {},
        timeout: 15000,
      },
      (res) => {
        let data = "";
        res.on("data", (chunk) => (data += chunk));
        res.on("end", () => {
          try {
            resolve(JSON.parse(data || "{}"));
          } catch {
            resolve({ ok: false, raw: data });
          }
        });
      }
    );

    req.on("error", (err) => {
      reject(
        new Error(
          `Cannot reach HeronEditor at http://${BRIDGE_HOST}:${BRIDGE_PORT} (${err.message}). Make sure HeronEditor.exe is running or call heron_launch_editor first.`
        )
      );
    });
    req.on("timeout", () => {
      req.destroy(new Error("Request to HeronEditor timed out"));
    });

    if (payload) req.write(payload);
    req.end();
  });
}

const TOOLS = [
  {
    name: "heron_launch_editor",
    description: "Launch HeronEditor.exe in the background if it is not already running.",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "heron_get_status",
    description: "Get the current HeronEditor status (Edit/Play state, Scene/Game view mode, scene path, entity count).",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "heron_list_entities",
    description: "List all entities in the active scene with their IDs, names, transforms, and attached components.",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "heron_list_scripts",
    description: "List all registered C++ NativeScript class names available in HeronEngine.",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "heron_create_entity",
    description: "Create a new entity in the active scene with optional primitive mesh, transform, and color.",
    inputSchema: {
      type: "object",
      properties: {
        name: { type: "string", description: "Entity name" },
        primitive: {
          type: "string",
          enum: ["None", "Cube", "Plane", "Cylinder", "Sphere", "Custom"],
          description: "Optional primitive mesh type",
        },
        position: { type: "array", items: { type: "number" }, minItems: 3, maxItems: 3 },
        rotationDeg: { type: "array", items: { type: "number" }, minItems: 3, maxItems: 3 },
        scale: { type: "array", items: { type: "number" }, minItems: 3, maxItems: 3 },
        color: { type: "array", items: { type: "number" }, minItems: 3, maxItems: 4 },
        modelPath: { type: "string", description: "Path to .obj file when primitive is Custom" },
        texturePath: { type: "string", description: "Optional diffuse texture path" },
      },
      required: ["name"],
    },
  },
  {
    name: "heron_delete_entity",
    description: "Delete an entity from the active scene by name or numeric ID.",
    inputSchema: {
      type: "object",
      properties: {
        name: { type: "string" },
        id: { type: "number" },
      },
    },
  },
  {
    name: "heron_select_entity",
    description: "Select an entity in the HeronEditor viewport and inspector by name or ID.",
    inputSchema: {
      type: "object",
      properties: {
        name: { type: "string" },
        id: { type: "number" },
      },
    },
  },
  {
    name: "heron_set_transform",
    description: "Update an entity's position, rotationDeg, or scale.",
    inputSchema: {
      type: "object",
      properties: {
        name: { type: "string" },
        id: { type: "number" },
        position: { type: "array", items: { type: "number" }, minItems: 3, maxItems: 3 },
        rotationDeg: { type: "array", items: { type: "number" }, minItems: 3, maxItems: 3 },
        scale: { type: "array", items: { type: "number" }, minItems: 3, maxItems: 3 },
      },
    },
  },
  {
    name: "heron_add_or_update_component",
    description: "Add or update a component on an entity (RigidBody3D, BoxCollider3D, SphereCollider3D, CapsuleCollider3D, Camera, Light, Environment, ParticleEmitter, NativeScript, Skybox, Audio, Terrain, UIWidget).",
    inputSchema: {
      type: "object",
      properties: {
        name: { type: "string", description: "Target entity name" },
        id: { type: "number", description: "Target entity numeric ID" },
        component: {
          type: "string",
          enum: ["RigidBody3D", "BoxCollider3D", "SphereCollider3D", "CapsuleCollider3D", "Camera", "Light", "Environment", "ParticleEmitter", "NativeScript", "LuaScript", "Skybox", "Audio", "Terrain", "UIWidget"],
        },
        properties: {
          type: "object",
          description: "Component-specific fields (e.g. scriptName, type, fixedRotation, size, radius, height, isTrigger, friction, restitution, primary, fov, intensity, range, castShadows, color, ambientColor, ambientIntensity, fogEnabled, fogColor, fogDensity, exposure, play, loop, shuffle, paths, heightScale, resolution, text, position, fontSize, value, visible)",
        },
      },
      required: ["component"],
    },
  },
  {
    name: "heron_new_scene",
    description: "Create a new empty scene in HeronEditor.",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "heron_open_scene",
    description: "Open a .heron YAML scene file in HeronEditor.",
    inputSchema: {
      type: "object",
      properties: {
        path: { type: "string", description: "Path to the .heron scene file" },
      },
      required: ["path"],
    },
  },
  {
    name: "heron_save_scene",
    description: "Save the active scene to a .heron YAML file.",
    inputSchema: {
      type: "object",
      properties: {
        path: { type: "string", description: "Destination .heron file path" },
      },
    },
  },
  {
    name: "heron_play_scene",
    description: "Enter Play mode (starts scripts, physics, and audio simulation).",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "heron_stop_scene",
    description: "Stop Play mode and return to Edit mode.",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "heron_set_view_mode",
    description: "Switch the viewport tab between Scene (editor camera) and Game (primary CameraComponent).",
    inputSchema: {
      type: "object",
      properties: {
        mode: { type: "string", enum: ["Scene", "Game"] },
      },
      required: ["mode"],
    },
  },
  {
    name: "heron_compile_scripts",
    description: "Compile GameProject C++ scripts and hot-reload GameProject.dll inside HeronEditor.",
    inputSchema: { type: "object", properties: {} },
  },
  {
    name: "heron_save_prefab",
    description: "Save an entity (and its children) as a .heronprefab asset.",
    inputSchema: {
      type: "object",
      properties: {
        name: { type: "string", description: "Entity name" },
        id: { type: "number", description: "Entity numeric ID" },
        path: { type: "string", description: "Output .heronprefab path (default assets/prefabs/<name>.heronprefab)" },
      },
    },
  },
  {
    name: "heron_instantiate_prefab",
    description: "Instantiate a .heronprefab file into the active scene.",
    inputSchema: {
      type: "object",
      properties: {
        path: { type: "string", description: "Path to the .heronprefab file" },
        position: { type: "array", items: { type: "number" }, minItems: 3, maxItems: 3 },
      },
      required: ["path"],
    },
  },
  {
    name: "heron_export_game",
    description: "Export the active scene and assets as a standalone playable HeronRuntime package.",
    inputSchema: {
      type: "object",
      properties: {
        directory: { type: "string", description: "Output folder path" },
        name: { type: "string", description: "Executable & window title (default HeronGame)" },
      },
      required: ["directory"],
    },
  },
];

async function handleToolCall(name, args = {}) {
  switch (name) {
    case "heron_launch_editor": {
      const exePath = path.join(ENGINE_ROOT, "build-mingw", "HeronEditor", "HeronEditor.exe");
      const child = spawn(exePath, [], {
        cwd: ENGINE_ROOT,
        detached: true,
        stdio: "ignore",
      });
      child.unref();
      return { ok: true, launched: exePath };
    }
    case "heron_get_status":
      return await callBridge("GET", "/status");
    case "heron_list_entities":
      return await callBridge("GET", "/scene");
    case "heron_list_scripts":
      return await callBridge("GET", "/scripts");
    case "heron_create_entity":
      return await callBridge("POST", "/entity/create", args);
    case "heron_delete_entity":
      return await callBridge("POST", "/entity/delete", args);
    case "heron_select_entity":
      return await callBridge("POST", "/entity/select", args);
    case "heron_set_transform":
      return await callBridge("POST", "/entity/transform", args);
    case "heron_add_or_update_component":
      return await callBridge("POST", "/entity/component", args);
    case "heron_new_scene":
      return await callBridge("POST", "/scene/new", {});
    case "heron_open_scene":
      return await callBridge("POST", "/scene/open", args);
    case "heron_save_scene":
      return await callBridge("POST", "/scene/save", args);
    case "heron_play_scene":
      return await callBridge("POST", "/editor/play", {});
    case "heron_stop_scene":
      return await callBridge("POST", "/editor/stop", {});
    case "heron_set_view_mode":
      return await callBridge("POST", "/editor/view", args);
    case "heron_compile_scripts":
      return await callBridge("POST", "/editor/compile", {});
    case "heron_save_prefab":
      return await callBridge("POST", "/prefab/save", args);
    case "heron_instantiate_prefab":
      return await callBridge("POST", "/prefab/instantiate", args);
    case "heron_export_game":
      return await callBridge("POST", "/editor/export", args);
    default:
      throw new Error(`Unknown tool: ${name}`);
  }
}

function sendResponse(msg) {
  process.stdout.write(JSON.stringify(msg) + "\n");
}

const rl = readline.createInterface({ input: process.stdin, crlfDelay: Infinity });

rl.on("line", async (line) => {
  const trimmed = line.trim();
  if (!trimmed) return;

  let req;
  try {
    req = JSON.parse(trimmed);
  } catch {
    return;
  }

  const { id, method, params } = req;
  if (id === undefined || id === null) {
    // Notification (e.g. notifications/initialized) - no response
    return;
  }

  try {
    if (method === "initialize") {
      sendResponse({
        jsonrpc: "2.0",
        id,
        result: {
          protocolVersion: params?.protocolVersion || "2024-11-05",
          capabilities: { tools: {} },
          serverInfo: { name: "heron-engine-mcp", version: "1.0.0" },
        },
      });
    } else if (method === "tools/list") {
      sendResponse({
        jsonrpc: "2.0",
        id,
        result: { tools: TOOLS },
      });
    } else if (method === "tools/call") {
      const result = await handleToolCall(params?.name, params?.arguments || {});
      sendResponse({
        jsonrpc: "2.0",
        id,
        result: {
          content: [{ type: "text", text: JSON.stringify(result, null, 2) }],
          isError: result?.ok === false,
        },
      });
    } else {
      sendResponse({
        jsonrpc: "2.0",
        id,
        error: { code: -32601, message: `Method not found: ${method}` },
      });
    }
  } catch (err) {
    sendResponse({
      jsonrpc: "2.0",
      id,
      result: {
        content: [{ type: "text", text: `Error: ${err.message}` }],
        isError: true,
      },
    });
  }
});
