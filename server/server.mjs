import http from "node:http";
import { timingSafeEqual } from "node:crypto";

const PORT = Number(process.env.PORT || 8787);
const API_KEY = process.env.OPENAI_API_KEY || "";
const MODEL = process.env.OPENAI_MODEL || "gpt-6.3-astra";
const DEVICE_TOKEN = process.env.DEVICE_TOKEN || "";
const MAX_BODY_BYTES = 8 * 1024;
const MAX_MESSAGES = 8;
const MAX_MESSAGE_CHARS = 1200;

const instructions = [
  "You are 4F, a concise AI assistant displayed on a small handheld device.",
  "The device user may be a minor. Keep responses age-appropriate and safe.",
  "Do not provide instructions for dangerous activities, weapons, evasion, or restricted goods.",
  "This gateway is chat-only. You cannot operate device hardware or execute Bruce tools.",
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
      // Do not forward provider details or secrets to the handheld.
      return sendJson(res, 502, { error: "ai_provider_error" });
    }

    const answer = extractOutputText(responseJson);
    if (!answer) return sendJson(res, 502, { error: "empty_ai_response" });
    return sendJson(res, 200, { answer });
  } catch {
    return sendJson(res, 502, { error: "ai_gateway_unavailable" });
  }
});

server.listen(PORT, "0.0.0.0", () => {
  console.log(`4F AI gateway listening on port ${PORT}`);
});
