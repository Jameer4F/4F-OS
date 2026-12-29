import http from "node:http";
import { timingSafeEqual } from "node:crypto";
import WebSocket, { WebSocketServer } from "ws";

const PORT = Number(process.env.PORT || 8787);
const API_KEY = process.env.OPENAI_API_KEY || "";
const MODEL = process.env.OPENAI_MODEL || "gpt-6.3-astra";
const REALTIME_MODEL = process.env.OPENAI_REALTIME_MODEL || "gpt-realtime-2.1-mini";
const DEVICE_TOKEN = process.env.DEVICE_TOKEN || "";
const MAX_BODY_BYTES = 8 * 1024;
const MAX_MESSAGES = 8;
const MAX_MESSAGE_CHARS = 1200;
const MAX_VOICE_SESSIONS = 1;
const MAX_VOICE_SESSION_MS = 10 * 60 * 1000;

const instructions = [
  "You are 4F, a concise AI assistant displayed on a small handheld device.",
  "The device user may be a minor. Keep responses age-appropriate and safe.",
  "Do not provide instructions for dangerous activities, weapons, evasion, or restricted goods.",
  "This assistant is for conversation only. You cannot operate Bruce hardware or execute Bruce tools.",
  "Never claim that you changed device settings or performed an action.",
  "Prefer short, readable answers. Ask a brief follow-up when essential."
].join(" ");

function sendJson(res, statusCode, payload) {
  const body = JSON.stringify(payload);
  res.writeHead(statusCode, {
    "content-type": "application/json; charset=utf-8",
    "content-length": Buffer.byteLength(body),
    "cache-control": "no-store"
  });
  res.end(body);
}

function safeTokenMatch(provided, expected) {
  if (!provided || !expected) return false;
  const a = Buffer.from(provided);
  const b = Buffer.from(expected);
  return a.length === b.length && timingSafeEqual(a, b);
}

async function readJson(req) {
  const chunks = [];
  let size = 0;
  for await (const chunk of req) {
    size += chunk.length;
    if (size > MAX_BODY_BYTES) throw new Error("BODY_TOO_LARGE");
    chunks.push(chunk);
  }
  return JSON.parse(Buffer.concat(chunks).toString("utf8"));
}

function validateMessages(value) {
  if (!Array.isArray(value) || value.length === 0 || value.length > MAX_MESSAGES) {
    throw new Error("INVALID_MESSAGES");
  }
  return value.map((message) => {
    if (!message || !["user", "assistant"].includes(message.role) ||
        typeof message.content !== "string" ||
        message.content.length === 0 ||
        message.content.length > MAX_MESSAGE_CHARS) {
      throw new Error("INVALID_MESSAGE");
    }
    return { role: message.role, content: message.content };
  });
}

function extractOutputText(responseJson) {
  const output = Array.isArray(responseJson.output) ? responseJson.output : [];
  const parts = [];
  for (const item of output) {
    if (item?.type !== "message" || !Array.isArray(item.content)) continue;
    for (const part of item.content) {
      if (part?.type === "output_text" && typeof part.text === "string") {
        parts.push(part.text);
      }
    }
  }
  return parts.join("\n").trim();
}

const server = http.createServer(async (req, res) => {
  if (req.method === "GET" && req.url === "/health") {
    return sendJson(res, 200, { ok: true, service: "4f-ai-gateway" });
  }

  if (req.method !== "POST" || req.url !== "/v1/chat") {
    return sendJson(res, 404, { error: "not_found" });
  }

  const headerToken = req.headers["x-device-token"];
  const providedToken = Array.isArray(headerToken) ? headerToken[0] : headerToken;
  if (!safeTokenMatch(providedToken, DEVICE_TOKEN)) {
    return sendJson(res, 401, { error: "unauthorized" });
  }

  if (!API_KEY) {
    return sendJson(res, 503, { error: "ai_service_not_configured" });
  }

  let messages;
  try {
    const body = await readJson(req);
    messages = validateMessages(body.messages);
  } catch (error) {
    const tooLarge = error.message === "BODY_TOO_LARGE";
    return sendJson(res, tooLarge ? 413 : 400, {
      error: tooLarge ? "request_too_large" : "invalid_request"
    });
  }

  try {
    const apiResponse = await fetch("https://api.openai.com/v1/responses", {
      method: "POST",
      headers: {
        authorization: `Bearer ${API_KEY}`,
        "content-type": "application/json"
      },
      body: JSON.stringify({
        model: MODEL,
        instructions,
        input: messages,
        store: false,
        max_output_tokens: 320
      }),
      signal: AbortSignal.timeout(30000)
    });

    const responseJson = await apiResponse.json().catch(() => ({}));
    if (!apiResponse.ok) {
      return sendJson(res, 502, { error: "ai_provider_error" });
    }

    const answer = extractOutputText(responseJson);
    if (!answer) return sendJson(res, 502, { error: "empty_ai_response" });
    return sendJson(res, 200, { answer });
  } catch {
    return sendJson(res, 502, { error: "ai_gateway_unavailable" });
  }
});

const voiceSockets = new WebSocketServer({
  noServer: true,
  maxPayload: 64 * 1024,
  perMessageDeflate: false
});

let activeVoiceSessions = 0;

server.on("upgrade", (req, socket, head) => {
  let requestUrl;
  try {
    requestUrl = new URL(req.url || "/", "http://localhost");
  } catch {
    socket.destroy();
    return;
  }

  if (requestUrl.pathname !== "/v1/voice") {
    socket.destroy();
    return;
  }

  const headerToken = req.headers["x-device-token"];
  const providedToken = Array.isArray(headerToken) ? headerToken[0] : headerToken;
  if (!safeTokenMatch(providedToken, DEVICE_TOKEN)) {
    socket.write("HTTP/1.1 401 Unauthorized\r\nConnection: close\r\n\r\n");
    socket.destroy();
    return;
  }

  if (!API_KEY) {
    socket.write("HTTP/1.1 503 Service Unavailable\r\nConnection: close\r\n\r\n");
    socket.destroy();
    return;
  }

  if (activeVoiceSessions >= MAX_VOICE_SESSIONS) {
    socket.write("HTTP/1.1 429 Too Many Requests\r\nConnection: close\r\n\r\n");
    socket.destroy();
    return;
  }

  voiceSockets.handleUpgrade(req, socket, head, (deviceSocket) => {
    voiceSockets.emit("connection", deviceSocket);
  });
});

voiceSockets.on("connection", (deviceSocket) => {
  activeVoiceSessions += 1;
  let sessionClosed = false;

  const upstreamUrl =
      `wss://api.openai.com/v1/realtime?model=${encodeURIComponent(REALTIME_MODEL)}`;
  const upstream = new WebSocket(upstreamUrl, {
    headers: {
      Authorization: `Bearer ${API_KEY}`,
      "OpenAI-Safety-Identifier": "4f-t-embed-device"
    },
    maxPayload: 2 * 1024 * 1024,
    perMessageDeflate: false
  });

  const sessionTimer = setTimeout(() => {
    if (deviceSocket.readyState === WebSocket.OPEN) {
      deviceSocket.send(JSON.stringify({
        type: "gateway.status",
        status: "VOICE SESSION TIME LIMIT"
      }));
    }
    deviceSocket.close(1000, "voice session time limit");
    upstream.close(1000, "voice session time limit");
  }, MAX_VOICE_SESSION_MS);

  function closePair(code = 1000, reason = "closed") {
    if (sessionClosed) return;
    sessionClosed = true;
    clearTimeout(sessionTimer);
    if (deviceSocket.readyState === WebSocket.OPEN) {
      deviceSocket.close(code, reason);
    }
    if (upstream.readyState === WebSocket.OPEN ||
        upstream.readyState === WebSocket.CONNECTING) {
      upstream.close(code, reason);
    }
    activeVoiceSessions = Math.max(0, activeVoiceSessions - 1);
  }

  upstream.on("open", () => {
    const configuration = {
      type: "session.update",
      session: {
        type: "realtime",
        instructions,
        output_modalities: ["audio"],
        audio: {
          input: {
            format: { type: "audio/pcm", rate: 24000 },
            noise_reduction: { type: "near_field" },
            transcription: { model: "gpt-transcribe" },
            turn_detection: {
              type: "server_vad",
              create_response: true,
              interrupt_response: true,
              prefix_padding_ms: 300,
              silence_duration_ms: 650,
              threshold: 0.5
            }
          },
          output: {
            format: { type: "audio/pcm", rate: 24000 },
            voice: "marin"
          }
        }
      }
    };

    upstream.send(JSON.stringify(configuration));
    if (deviceSocket.readyState === WebSocket.OPEN) {
      deviceSocket.send(JSON.stringify({
        type: "gateway.status",
        status: "SECURE VOICE LINK OPEN"
      }));
    }
  });

  deviceSocket.on("message", (message, isBinary) => {
    if (upstream.readyState !== WebSocket.OPEN) return;
    upstream.send(message, { binary: isBinary });
  });

  upstream.on("message", (message, isBinary) => {
    if (deviceSocket.readyState !== WebSocket.OPEN) return;
    deviceSocket.send(message, { binary: isBinary });
  });

  upstream.on("error", () => {
    if (deviceSocket.readyState === WebSocket.OPEN) {
      deviceSocket.send(JSON.stringify({
        type: "gateway.error",
        error: "VOICE_PROVIDER_UNAVAILABLE"
      }));
    }
    closePair(1011, "voice provider unavailable");
  });

  deviceSocket.on("error", () => closePair(1011, "device socket error"));
  deviceSocket.on("close", () => closePair(1000, "device disconnected"));
  upstream.on("close", () => closePair(1000, "provider disconnected"));
});

server.listen(PORT, "0.0.0.0", () => {
  console.log(`4F AI gateway listening on port ${PORT}`);
});
