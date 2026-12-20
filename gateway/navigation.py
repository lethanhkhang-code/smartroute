"""Thong tin chi duong tu nha cung cap; khong tu suy dien huong re."""
import html
import math
import re


def describe(maps, points, vehicle):
    result = []
    for start, end in zip(points, points[1:]):
        row = {"minutes": None, "meters": None, "instructions": []}
        if vehicle != "walk" and maps.api_key:
            try:
                data = maps._get_json("/v2/direction", {
                    "origin": f"{start[0]},{start[1]}",
                    "destination": f"{end[0]},{end[1]}", "vehicle": vehicle})
                legs = data["routes"][0]["legs"]
                seconds = sum(leg["duration"]["value"] for leg in legs)
                meters = sum(leg["distance"]["value"] for leg in legs)
                if not math.isfinite(seconds) or not math.isfinite(meters) or seconds < 0 or meters < 0:
                    raise ValueError("invalid navigation totals")
                row.update(minutes=math.ceil(seconds / 60), meters=meters)
                for leg in legs:
                    for step in leg.get("steps", []):
                        instruction = step.get("html_instructions") or step.get("instructions")
                        if isinstance(instruction, str):
                            text = html.unescape(re.sub(r"<[^>]*>", " ", instruction))
                            row["instructions"].append(" ".join(text.split()))
            except (OSError, RuntimeError, ValueError, KeyError, IndexError, TypeError):
                pass
        if row["minutes"] is None:
            mode = {"bike": "motorcycle", "car": "car", "walk": "pedestrian"}[vehicle]
            route = maps._tomtom_route([start, end], mode)
            seconds, meters = route.get("seconds"), route.get("meters")
            if (type(seconds) in (int, float) and type(meters) in (int, float)
                    and math.isfinite(seconds) and math.isfinite(meters) and seconds >= 0 and meters >= 0):
                row.update(minutes=math.ceil(seconds / 60), meters=meters)
        result.append(row)
    return result
