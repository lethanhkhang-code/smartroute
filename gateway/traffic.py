"""Lấy ô giao thông TomTom ở máy chủ để khóa không đi tới trình duyệt."""
import os
import re
from urllib.error import HTTPError
from urllib.request import Request, urlopen


def fetch_tile(path):
    match = re.fullmatch(r"/api/v1/traffic/([0-9]{1,2})/([0-9]{1,7})/([0-9]{1,7})[.]png", path)
    if not match:
        raise ValueError("Ô bản đồ không hợp lệ.")
    z, x, y = map(int, match.groups())
    if z > 22 or max(x, y) >= 2 ** z:
        raise ValueError("Tọa độ ô bản đồ không hợp lệ.")
    key = os.getenv("TOMTOM_API_KEY", "").strip()
    if not key:
        return 503, "Chưa cấu hình TOMTOM_API_KEY.", "no-store"
    url = (f"https://api.tomtom.com/maps/orbis/traffic/flow/raster/tile/{z}/{x}/{y}"
           "?apiVersion=2&style=light&tileSize=512")
    req = Request(url, headers={"TomTom-Api-Key": key, "Accept": "image/png"})
    try:
        with urlopen(req, timeout=8) as response:
            image = response.read()
            if image.startswith(b"\x89PNG\r\n\x1a\n"):
                return 200, image, response.headers.get("Cache-Control", "no-store")
    except HTTPError as error:
        if error.code in (401, 403):
            return 403, "Kiểm tra khóa và quyền Traffic API của TomTom.", "no-store"
        if error.code == 429:
            return 429, "TomTom đang giới hạn lượt tra cứu.", "no-store"
    except OSError:
        pass
    return 502, "Không tải được dữ liệu giao thông TomTom.", "no-store"
