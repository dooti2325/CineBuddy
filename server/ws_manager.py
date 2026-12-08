import json
from typing import List

from fastapi import WebSocket, WebSocketDisconnect, status


class WebSocketManager:
    """Tracks connected ESP32 clients and broadcasts JSON packets."""

    def __init__(self, max_connections: int = 10) -> None:
        self.active_connections: List[WebSocket] = []
        self.max_connections = max_connections

    async def connect(self, websocket: WebSocket) -> bool:
        if len(self.active_connections) >= self.max_connections:
            await websocket.close(code=status.WS_1008_POLICY_VIOLATION)
            return False
        await websocket.accept()
        self.active_connections.append(websocket)
        print(f"[WS] Client connected ({len(self.active_connections)}/{self.max_connections})")
        return True

    def disconnect(self, websocket: WebSocket) -> None:
        if websocket in self.active_connections:
            self.active_connections.remove(websocket)
            print(f"[WS] Client disconnected ({len(self.active_connections)}/{self.max_connections})")

    async def broadcast(self, payload: dict) -> None:
        if not self.active_connections:
            return
        raw = json.dumps(payload)
        for conn in list(self.active_connections):
            try:
                await conn.send_text(raw)
            except (WebSocketDisconnect, RuntimeError):
                self.disconnect(conn)
            except Exception as exc:
                print(f"[WS] Send error: {exc}")
                self.disconnect(conn)
