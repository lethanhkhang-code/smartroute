"""Kiem tra Trie va du phong API cho diem xuat phat, khong goi mang."""
import sys
from pathlib import Path
from unittest.mock import Mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gateway.cache import Cache
from gateway.places import PlaceBrowser

cache = Cache(":memory:")
maps = Mock(cache=cache)
browser = PlaceBrowser(maps)
place = dict(place_id="test-cho", name="Chợ Bến Thành", address="Quận 1", lat=10.772, lng=106.698)
try:
    cache.put("place:test-cho", place, 60)
    for text in ("c", "CHO BEN", "chợ bến"):
        result = browser.search(dict(text=text, coordinates_only=True))
        assert result["source"] == "Trie" and result["items"][0]["place_id"] == place["place_id"]
    maps.suggest.assert_not_called()
    browser.bookmark(dict(item=place, save=True))
    with cache.db:
        cache.db.execute("DELETE FROM cache")
    cache.rebuild()
    assert browser.search(dict(text="cho ben", coordinates_only=True))["items"][0]["saved"]
    maps.suggest.assert_not_called()
    maps.suggest.return_value = [dict(place, place_id="new")]
    result = browser.search(dict(text="new place", lat=10.77, lng=106.69, coordinates_only=True))
    assert result["source"] == "Goong" and result["items"][0]["place_id"] == "new"
    maps.suggest.assert_called_once_with("new place", 10.77, 106.69)
    maps.suggest.reset_mock()
    assert browser.search(dict(text=""))["items"] == []
    assert browser.search(dict(text="z"))["items"] == []
    maps.suggest.assert_not_called()
    print("Origin search: cache Trie, accent folding, bookmarks, API fallback, empty input PASS")
finally:
    browser.close()
    cache.db.close()
