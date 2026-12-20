import http from "node:http";
import { WebSocketServer, WebSocket } from "ws";

const PORT = Number(process.env.PORT || 10000);
const MAX_PAYLOAD = 16 * 1024 * 1024;
const CODE_PATTERN = /^\d{8}$/;
const sessions = new Map();
const attempts = new Map();

const server = http.createServer((req, res) => {
  if (req.url === "/healthz") {
    res.writeHead(200, { "content-type": "application/json", "cache-control": "no-store" });
    res.end(JSON.stringify({ ok: true, service: "MIRRORX relay" }));
    return;
  }
  res.writeHead(404, { "content-type": "text/plain" });
  res.end("Not found");
});

const wss = new WebSocketServer({
  noServer: true,
  maxPayload: MAX_PAYLOAD,
  perMessageDeflate: false
});

function allowAttempt(ip) {
  const now = Date.now();
  const recent = (attempts.get(ip) || []).filter(t => now - t < 60_000);
  if (recent.length >= 30) return false;
  recent.push(now);
  attempts.set(ip, recent);
  return true;
}

server.on("upgrade", (req, socket, head) => {
  const url = new URL(req.url || "/", "http://localhost");
  const role = url.searchParams.get("role");
  const code = url.searchParams.get("code");
  const ip = req.headers["x-forwarded-for"]?.split(",")[0]?.trim() || req.socket.remoteAddress || "unknown";

  if (url.pathname !== "/ws" || !["pc", "android"].includes(role) ||
      !CODE_PATTERN.test(code || "") || !allowAttempt(ip)) {
    socket.write("HTTP/1.1 403 Forbidden\r\nConnection: close\r\n\r\n");
    socket.destroy();
    return;
  }

  const room = sessions.get(code);
  if (role === "android" && (!room || !room.pc || room.pc.readyState !== WebSocket.OPEN)) {
    socket.write("HTTP/1.1 404 PC_NOT_ONLINE\r\nConnection: close\r\n\r\n");
    socket.destroy();
    return;
  }

  wss.handleUpgrade(req, socket, head, ws => {
    wss.emit("connection", ws, req, { role, code });
  });
});

wss.on("connection", (ws, _req, metadata) => {
  const { role, code } = metadata;
  let room = sessions.get(code);
  if (!room) {
    room = { pc: null, android: null, createdAt: Date.now() };
    sessions.set(code, room);
  }

  const previous = room[role];
  if (previous && previous.readyState === WebSocket.OPEN) previous.close(4001, "Replaced by a newer connection");
  room[role] = ws;

  if (role === "android" && room.pc?.readyState === WebSocket.OPEN) {
    room.pc.send(Buffer.from("MIRRORX_REMOTE_CLIENT_CONNECTED"), { binary: true });
  }
  if (role === "pc" && room.android?.readyState === WebSocket.OPEN) {
    room.android.close(4001, "PC reconnected; reconnect from the tablet");
    room.android = null;
  }

  ws.on("message", (data, isBinary) => {
    if (!isBinary) {
      ws.close(1003, "Binary tunnel frames only");
      return;
    }
    const peer = room[role === "pc" ? "android" : "pc"];
    if (peer?.readyState === WebSocket.OPEN) {
      if (peer.bufferedAmount > 8 * 1024 * 1024) {
        ws.close(1013, "Peer is too slow");
        peer.close(1013, "Peer is too slow");
        return;
      }
      peer.send(data, { binary: true });
    }
  });

  ws.on("close", () => {
    if (room[role] === ws) room[role] = null;
    const peer = room[role === "pc" ? "android" : "pc"];
    if (peer?.readyState === WebSocket.OPEN) peer.close(4002, "Remote peer disconnected");
    if (!room.pc && !room.android) sessions.delete(code);
  });

  ws.on("error", () => {});
});

server.listen(PORT, "0.0.0.0", () => {
  console.log(`MIRRORX relay listening on :${PORT}`);
});
