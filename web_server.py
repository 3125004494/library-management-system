#!/usr/bin/env python3
"""
文献管理系统本地 Web 服务与 C 桥接转发层（仅使用 Python 标准库）
用法示例：
  python web_server.py
  python web_server.py --port 8080 --data-dir .
"""

import argparse
import atexit
import json
import mimetypes
import os
import re
import signal
import subprocess
import sys
import threading
import time
import urllib.parse
from http import HTTPStatus
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path


ROOT_DIR = Path(__file__).resolve().parent
STATIC_FILES = {
    "/": "index.html",
    "/index.html": "index.html",
    "/styles.css": "styles.css",
    "/app.js": "app.js",
}
LOG_LINE_RE = re.compile(r"^\[(\d{4}-\d{2}-\d{2}\s+\d{2}:\d{2}:\d{2})\]\s*(.*)$")


def is_pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    if os.name == "nt":
        try:
            import ctypes
            PROCESS_QUERY_LIMITED_INFORMATION = 0x1000
            handle = ctypes.windll.kernel32.OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, False, pid)
            if not handle:
                return False
            code = ctypes.c_ulong()
            ok = ctypes.windll.kernel32.GetExitCodeProcess(handle, ctypes.byref(code))
            ctypes.windll.kernel32.CloseHandle(handle)
            return bool(ok and code.value == 259)  # STILL_ACTIVE
        except Exception:
            return False
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False


def sanitize_field(value) -> str:
    if value is None:
        return ""
    s = str(value).strip()
    return s


def has_forbidden_chars(s: str) -> bool:
    return any(ch in s for ch in ("\t", "\r", "\n", "|"))


class BridgeManager:
    def __init__(self, bridge_exe: Path, data_dir: Path):
        self.bridge_exe = bridge_exe
        self.data_dir = data_dir
        self.lock = threading.Lock()
        self.proc = None
        self.lock_file = self.data_dir / ".lib_web.lock"
        self.known_mtimes = {}
        self.external_changed = False
        self._closed = False

    def _snapshot_mtimes(self):
        snap = {}
        for fname in ("books.txt", "loans.txt"):
            p = self.data_dir / fname
            snap[fname] = p.stat().st_mtime_ns if p.exists() else None
        return snap

    def _check_external_change(self):
        cur = self._snapshot_mtimes()
        if cur != self.known_mtimes:
            self.external_changed = True
        return self.external_changed

    def _acquire_lockfile(self):
        if self.lock_file.exists():
            try:
                old = json.loads(self.lock_file.read_text(encoding="utf-8"))
                old_pid = int(old.get("pid", 0))
                if old_pid != os.getpid() and is_pid_alive(old_pid):
                    raise RuntimeError(
                        f"数据目录 {self.data_dir} 已被另一个 Web 服务实例 (PID={old_pid}) 占用，请先停止旧实例。"
                    )
            except RuntimeError:
                raise
            except Exception:
                pass
        payload = {
            "pid": os.getpid(),
            "startedAt": time.strftime("%Y-%m-%d %H:%M:%S"),
            "dataDir": str(self.data_dir),
        }
        self.lock_file.write_text(json.dumps(payload, ensure_ascii=False, indent=2), encoding="utf-8")

    def _release_lockfile(self):
        try:
            if self.lock_file.exists():
                data = json.loads(self.lock_file.read_text(encoding="utf-8"))
                if int(data.get("pid", 0)) == os.getpid():
                    self.lock_file.unlink(missing_ok=True)
        except Exception:
            pass

    def start(self):
        if not self.bridge_exe.exists():
            raise FileNotFoundError(f"未找到桥接可执行文件：{self.bridge_exe}")
        self.data_dir.mkdir(parents=True, exist_ok=True)
        self._acquire_lockfile()
        self.proc = subprocess.Popen(
            [str(self.bridge_exe)],
            cwd=str(self.data_dir),
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
            encoding="utf-8",
            errors="replace",
            bufsize=1,
        )
        ready_line = self.proc.stdout.readline()
        if not ready_line:
            err = self.proc.stderr.read()
            self._release_lockfile()
            raise RuntimeError(f"桥接进程启动失败：{err.strip() or '无输出'}")
        ready = json.loads(ready_line)
        self.known_mtimes = self._snapshot_mtimes()
        self.external_changed = False
        return ready

    def send(self, command: str, updates_disk: bool = False, resets_external_flag: bool = False) -> dict:
        with self.lock:
            if self.proc is None or self.proc.poll() is not None:
                raise RuntimeError("C 桥接进程未运行或已意外退出。")
            ext_before = self._check_external_change()
            self.proc.stdin.write(command + "\n")
            self.proc.stdin.flush()
            resp_line = self.proc.stdout.readline()
            if not resp_line:
                err = self.proc.stderr.read() if self.proc.stderr else ""
                raise RuntimeError(f"桥接进程未返回结果：{err.strip()}")
            data = json.loads(resp_line)
            if updates_disk and data.get("ok"):
                self.known_mtimes = self._snapshot_mtimes()
                self.external_changed = False
            elif resets_external_flag:
                self.known_mtimes = self._snapshot_mtimes()
                self.external_changed = False
            else:
                self.external_changed = ext_before
            data["externalChanged"] = self.external_changed
            data["dataDir"] = str(self.data_dir)
            return data

    def read_logs(self, order: str = "desc") -> dict:
        log_path = self.data_dir / "log.txt"
        if not log_path.exists():
            return {
                "ok": True,
                "exists": False,
                "path": str(log_path),
                "total": 0,
                "entries": [],
                "message": "暂无操作日志（log.txt 尚未生成）。",
            }
        try:
            raw = log_path.read_text(encoding="utf-8")
        except UnicodeDecodeError:
            try:
                raw = log_path.read_text(encoding="gbk", errors="replace")
            except Exception as exc:
                return {
                    "ok": False,
                    "exists": True,
                    "path": str(log_path),
                    "total": 0,
                    "entries": [],
                    "message": f"读取日志文件失败：{exc}",
                }
        except OSError as exc:
            return {
                "ok": False,
                "exists": True,
                "path": str(log_path),
                "total": 0,
                "entries": [],
                "message": f"读取日志文件失败：{exc}",
            }

        entries = []
        for idx, line in enumerate(raw.splitlines(), start=1):
            text = line.strip()
            if not text:
                continue
            m = LOG_LINE_RE.match(text)
            if m:
                action = m.group(2).split(" ", 1)[0] if m.group(2) else "记录"
                entries.append({
                    "line": idx,
                    "time": m.group(1),
                    "action": action,
                    "detail": m.group(2),
                    "raw": text,
                })
            else:
                entries.append({
                    "line": idx,
                    "time": "",
                    "action": "记录",
                    "detail": text,
                    "raw": text,
                })
        if order == "desc":
            entries.reverse()
        return {
            "ok": True,
            "exists": True,
            "path": str(log_path),
            "total": len(entries),
            "entries": entries,
            "message": f"共 {len(entries)} 条日志记录。" if entries else "日志文件为空。",
        }

    def close(self):
        if self._closed:
            return
        self._closed = True
        with self.lock:
            if self.proc is not None and self.proc.poll() is None:
                try:
                    self.proc.stdin.write("QUIT\n")
                    self.proc.stdin.flush()
                    self.proc.wait(timeout=3)
                except Exception:
                    try:
                        self.proc.terminate()
                    except Exception:
                        pass
            self._release_lockfile()


def make_handler(bridge: BridgeManager):
    class AppHandler(BaseHTTPRequestHandler):
        server_version = "LibMgmtWeb/1.0"

        def log_message(self, format, *args):
            # 保持控制台输出简洁
            sys.stderr.write(f"[HTTP] {self.address_string()} - {format % args}\n")

        def _send_json(self, payload: dict, status: int = HTTPStatus.OK):
            body = json.dumps(payload, ensure_ascii=False).encode("utf-8")
            self.send_response(status)
            self.send_header("Content-Type", "application/json; charset=utf-8")
            self.send_header("Content-Length", str(len(body)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(body)

        def _read_json_body(self) -> dict:
            length = int(self.headers.get("Content-Length", "0") or "0")
            if length <= 0:
                return {}
            if length > 64 * 1024:
                raise ValueError("请求体过大。")
            raw = self.rfile.read(length)
            try:
                data = json.loads(raw.decode("utf-8"))
            except Exception as exc:
                raise ValueError(f"JSON 解析失败：{exc}")
            if not isinstance(data, dict):
                raise ValueError("请求体必须是 JSON 对象。")
            return data

        def _serve_static(self, rel_path: str):
            filename = STATIC_FILES.get(rel_path)
            if not filename:
                self.send_error(HTTPStatus.NOT_FOUND, "Not Found")
                return
            target = (ROOT_DIR / filename).resolve()
            if target.parent != ROOT_DIR or not target.exists():
                self.send_error(HTTPStatus.NOT_FOUND, "File Not Found")
                return
            mime, _ = mimetypes.guess_type(str(target))
            if filename.endswith(".js"):
                mime = "application/javascript"
            content = target.read_bytes()
            self.send_response(HTTPStatus.OK)
            self.send_header("Content-Type", f"{mime or 'application/octet-stream'}; charset=utf-8")
            self.send_header("Content-Length", str(len(content)))
            self.send_header("Cache-Control", "no-store")
            self.end_headers()
            self.wfile.write(content)

        def do_GET(self):
            parsed = urllib.parse.urlparse(self.path)
            path = parsed.path

            if path == "/favicon.ico":
                self.send_response(HTTPStatus.NO_CONTENT)
                self.end_headers()
                return

            if path in STATIC_FILES:
                self._serve_static(path)
                return

            try:
                if path == "/api/state":
                    res = bridge.send("LIST")
                    self._send_json(res)
                    return

                if path == "/api/books":
                    qs = urllib.parse.parse_qs(parsed.query)
                    mode = (qs.get("mode", [""])[0] or "").strip()
                    q = (qs.get("q", [""])[0] or "").strip()
                    if not q or mode == "all":
                        res = bridge.send("LIST")
                    elif mode == "id":
                        if has_forbidden_chars(q):
                            self._send_json({"ok": False, "message": "文献号不能包含换行或分隔符。"}, HTTPStatus.BAD_REQUEST)
                            return
                        res = bridge.send(f"FIND_ID\t{q}")
                    elif mode == "author":
                        if has_forbidden_chars(q):
                            self._send_json({"ok": False, "message": "作者查询关键词不能包含 | 或换行符。"}, HTTPStatus.BAD_REQUEST)
                            return
                        res = bridge.send(f"FIND_AUTHOR\t{q}")
                    else:
                        self._send_json({"ok": False, "message": "不支持的查询方式。"}, HTTPStatus.BAD_REQUEST)
                        return
                    self._send_json(res, HTTPStatus.OK if res.get("ok") else HTTPStatus.BAD_REQUEST)
                    return

                if path.startswith("/api/books/"):
                    book_id = path[len("/api/books/"):].strip("/")
                    if not book_id or "/" in book_id:
                        self._send_json({"ok": False, "message": "无效的文献路径。"}, HTTPStatus.NOT_FOUND)
                        return
                    res = bridge.send(f"DETAIL\t{book_id}")
                    status = HTTPStatus.OK if res.get("ok") else HTTPStatus.NOT_FOUND
                    self._send_json(res, status)
                    return

                if path == "/api/btree":
                    res = bridge.send("BTREE")
                    self._send_json(res)
                    return

                if path == "/api/logs":
                    qs = urllib.parse.parse_qs(parsed.query)
                    order = (qs.get("order", ["desc"])[0] or "desc").strip().lower()
                    res = bridge.read_logs(order="asc" if order == "asc" else "desc")
                    self._send_json(res, HTTPStatus.OK if res.get("ok") else HTTPStatus.INTERNAL_SERVER_ERROR)
                    return

                self._send_json({"ok": False, "message": "接口不存在。"}, HTTPStatus.NOT_FOUND)
            except Exception as exc:
                self._send_json({"ok": False, "message": str(exc)}, HTTPStatus.INTERNAL_SERVER_ERROR)

        def do_POST(self):
            parsed = urllib.parse.urlparse(self.path)
            path = parsed.path
            try:
                body = self._read_json_body()
            except ValueError as exc:
                self._send_json({"ok": False, "message": str(exc)}, HTTPStatus.BAD_REQUEST)
                return

            try:
                if path == "/api/books":
                    bid = sanitize_field(body.get("id"))
                    name = sanitize_field(body.get("name"))
                    author = sanitize_field(body.get("author"))
                    qty = sanitize_field(body.get("qty"))
                    if any(has_forbidden_chars(v) for v in (bid, name, author, qty)):
                        self._send_json({"ok": False, "message": "输入不能包含 |、制表符或换行符。"}, HTTPStatus.BAD_REQUEST)
                        return
                    res = bridge.send(f"ADD\t{bid}\t{name}\t{author}\t{qty}", updates_disk=True)
                    self._send_json(res, HTTPStatus.OK if res.get("ok") else HTTPStatus.BAD_REQUEST)
                    return

                m = re.fullmatch(r"/api/books/([^/]+)/(borrow|return|reserve)", path)
                if m:
                    bid, action = m.group(1), m.group(2)
                    cert = sanitize_field(body.get("cert"))
                    if has_forbidden_chars(bid) or has_forbidden_chars(cert):
                        self._send_json({"ok": False, "message": "证件号或文献号不能包含 |、制表符或换行符。"}, HTTPStatus.BAD_REQUEST)
                        return
                    if action == "borrow":
                        days = sanitize_field(body.get("days"))
                        if has_forbidden_chars(days):
                            self._send_json({"ok": False, "message": "借期格式无效。"}, HTTPStatus.BAD_REQUEST)
                            return
                        res = bridge.send(f"BORROW\t{bid}\t{cert}\t{days}", updates_disk=True)
                    elif action == "return":
                        res = bridge.send(f"RETURN\t{bid}\t{cert}", updates_disk=True)
                    else:
                        res = bridge.send(f"RESERVE\t{bid}\t{cert}", updates_disk=False)
                    self._send_json(res, HTTPStatus.OK if res.get("ok") else HTTPStatus.BAD_REQUEST)
                    return

                if path == "/api/btree/rebuild":
                    order = sanitize_field(body.get("order"))
                    if has_forbidden_chars(order):
                        self._send_json({"ok": False, "message": "阶数格式无效。"}, HTTPStatus.BAD_REQUEST)
                        return
                    res = bridge.send(f"REBUILD\t{order}")
                    self._send_json(res, HTTPStatus.OK if res.get("ok") else HTTPStatus.BAD_REQUEST)
                    return

                if path == "/api/reload":
                    res = bridge.send("RELOAD", resets_external_flag=True)
                    self._send_json(res)
                    return

                self._send_json({"ok": False, "message": "接口不存在。"}, HTTPStatus.NOT_FOUND)
            except Exception as exc:
                self._send_json({"ok": False, "message": str(exc)}, HTTPStatus.INTERNAL_SERVER_ERROR)

        def do_DELETE(self):
            parsed = urllib.parse.urlparse(self.path)
            path = parsed.path
            m = re.fullmatch(r"/api/books/([^/]+)", path)
            if not m:
                self._send_json({"ok": False, "message": "接口不存在。"}, HTTPStatus.NOT_FOUND)
                return
            bid = m.group(1)
            if has_forbidden_chars(bid):
                self._send_json({"ok": False, "message": "文献号格式无效。"}, HTTPStatus.BAD_REQUEST)
                return
            try:
                res = bridge.send(f"REMOVE\t{bid}", updates_disk=True)
                self._send_json(res, HTTPStatus.OK if res.get("ok") else HTTPStatus.BAD_REQUEST)
            except Exception as exc:
                self._send_json({"ok": False, "message": str(exc)}, HTTPStatus.INTERNAL_SERVER_ERROR)

    return AppHandler


def main():
    parser = argparse.ArgumentParser(description="文献管理系统 Web 本地桥接服务器")
    parser.add_argument("--host", default="127.0.0.1", help="监听地址，默认 127.0.0.1")
    parser.add_argument("--port", type=int, default=8080, help="监听端口，默认 8080")
    parser.add_argument("--data-dir", default=".", help="books.txt / loans.txt / log.txt 所在目录")
    parser.add_argument("--bridge", default=str(ROOT_DIR / ("web_bridge.exe" if os.name == "nt" else "web_bridge")),
                        help="C 桥接可执行文件路径")
    args = parser.parse_args()

    data_dir = Path(args.data_dir).resolve()
    bridge_exe = Path(args.bridge).resolve()

    bridge = BridgeManager(bridge_exe=bridge_exe, data_dir=data_dir)
    ready = bridge.start()
    atexit.register(bridge.close)

    def _handle_signal(signum, frame):
        bridge.close()
        sys.exit(0)

    signal.signal(signal.SIGINT, _handle_signal)
    if hasattr(signal, "SIGTERM"):
        signal.signal(signal.SIGTERM, _handle_signal)

    server = ThreadingHTTPServer((args.host, args.port), make_handler(bridge))
    summary = ready.get("summary", {})
    print(f"文献管理系统 Web 服务已启动：http://{args.host}:{args.port}/")
    print(f"数据目录：{data_dir}")
    print(f"已加载馆藏：{summary.get('bookTypes', 0)} 种，总册数 {summary.get('totalCopies', 0)} 册，B 树 {summary.get('btreeOrder', 3)} 阶")
    print("按 Ctrl+C 停止服务。")

    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        bridge.close()


if __name__ == "__main__":
    main()
