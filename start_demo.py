"""Khoi dong Gateway tu dung thu muc vua giai nen."""
import os
import threading
import webbrowser
from pathlib import Path
from http.server import ThreadingHTTPServer
from urllib.request import urlopen

root = Path(__file__).resolve().parent
os.chdir(root)
binary_dir = next((directory for directory in (root/"build-destination",root/"build-ui-restore",root/"core/bin")
                   if all((directory/(name+".exe")).is_file() for name in ("smartroute","manual_cli","local_graph","place_index"))),root/"core/bin")
for name in ("smartroute", "manual_cli", "local_graph", "place_index"):
    if not (binary_dir / (name+".exe")).is_file():
        raise SystemExit("Thieu core/bin/"+name+".exe. Hay giai nen day du goi Demo Windows.")
os.environ.update(CORE_EXE=str(binary_dir/"smartroute.exe"),
                  MANUAL_EXE=str(binary_dir/"manual_cli.exe"), SR_H2="ON")
from gateway import app

def open_page():
    try:
        with urlopen(url+"/api/v1/health", timeout=8) as response:
            if response.status == 200:
                webbrowser.open(url)
    except OSError:
        print("Hay mo thu cong",url)

if __name__ == "__main__":
    try:
        server=ThreadingHTTPServer(("127.0.0.1",int(os.getenv("GATEWAY_PORT","8000"))),app.RequestHandler)
    except (OSError, ValueError, OverflowError):
        raise SystemExit("Cong khong hop le hoac dang ban. Doi GATEWAY_PORT trong .env.")
    url="http://127.0.0.1:"+str(server.server_port)
    status=app.GATEWAY.health()[1]
    if not status["gemini_configured"] or not status["goong_configured"]:
        print("Dung du lieu mau khi chua du cau hinh Gemini va Goong.")
    print("SmartRoute",url,"- Ctrl+C de dung",flush=True)
    threading.Thread(target=open_page,daemon=True).start()
    try:
        server.serve_forever()
    except KeyboardInterrupt:
        pass
    finally:
        server.server_close()
        app.manual.close()
