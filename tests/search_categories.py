"""Offline regression checks for Gemini's separate search intents."""
import sys
import unittest
from pathlib import Path
from unittest.mock import patch
import json

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from gateway.llm import LlmClient
from gateway.maps import MapsClient, complete_place
from gateway.schema import normalize_categories


class CategorySearchTests(unittest.TestCase):
    def test_gemini_multi_intent(self):
        categories = [dict(tag="food", dish="phở"), dict(tag="cafe", venue="Quán A")]
        llm = LlmClient("test")
        previous = {"categories": categories, "budget": 200000}
        with patch.object(llm, "_call_gemini", return_value=json.dumps(dict(
                categories=categories, dish="phở cà phê", min_stops=1, max_stops=1))) as api:
            result = llm.parse_request("ăn phở rồi uống cà phê", previous)
        self.assertEqual(result["dish"], "")
        self.assertEqual(result["min_stops"], 2)
        self.assertEqual(result["max_stops"], 2)
        self.assertEqual(result["required_interests"], ["food", "cafe"])
        self.assertIn('"categories"', api.call_args.args[1])

    def test_separate_queries_and_merge_duplicate_place(self):
        # Avoid opening the application's SQLite cache or reading API credentials.
        maps = MapsClient.__new__(MapsClient)
        categories = normalize_categories([
            dict(tag="food", dish="phở"), dict(tag="cafe", venue="Quán A"),
            dict(tag="food", dish="bún")])
        detail = dict(place_id="same", name="Phở Bún Quán A", address="Q1", lat=10.77, lng=106.69)
        with patch.object(maps, "autocomplete", return_value=[dict(
                place_id="same", description="Phở Bún Quán A, Q1")]) as search, \
                patch.object(maps, "place_detail", return_value=detail):
            result = maps.search_candidates(10.77, 106.69, ["food", "cafe"], categories=categories)
        self.assertEqual([c.args[0] for c in search.call_args_list], ["phở", "Quán A", "bún"])
        self.assertEqual(len(result), 1)
        self.assertEqual(result[0]["tags"], ["food", "cafe"])
        self.assertEqual(result[0]["intent_ids"], [0, 1, 2])

    def test_fifty_complete_results_and_bounded_detail_calls(self):
        maps = MapsClient.__new__(MapsClient)
        def detail(pid):
            return dict(place_id=pid, name="Quán " + pid, address="Q1",
                        lat=10.77, lng=106.69, provider_details={"phone": "0123456789"})
        predictions = [dict(place_id=str(i)) for i in range(70)]
        with patch.object(maps, "autocomplete", return_value=predictions) as search, \
                patch.object(maps, "place_detail", side_effect=detail) as fetch:
            results = maps.search_candidates(10.77, 106.69, ["cafe"])
        self.assertEqual(search.call_args.kwargs["limit"], 50)
        self.assertEqual(len(results), 50)
        self.assertEqual(fetch.call_count, 50)
        self.assertTrue(all(complete_place(p) for p in results))
        self.assertEqual(results[0]["provider_details"]["phone"], "0123456789")
        self.assertEqual(results[0]["data_quality"]["opening_hours"], "ESTIMATED")

    def test_missing_detail_is_not_returned(self):
        maps = MapsClient.__new__(MapsClient)
        invalid = [None, dict(place_id="1", name="A", address="", lat=10, lng=106),
                   dict(place_id="2", name="B", address="Q1", lat=float("nan"), lng=106)]
        with patch.object(maps, "autocomplete", return_value=[dict(place_id=str(i)) for i in range(3)]), \
                patch.object(maps, "place_detail", side_effect=invalid):
            self.assertEqual(maps.search_candidates(10.77, 106.69, ["cafe"]), [])

    def test_detail_preserves_provider_fields(self):
        from unittest.mock import MagicMock
        maps = MapsClient.__new__(MapsClient)
        maps.cache = MagicMock()
        maps.cache.get.return_value = None
        raw = dict(place_id="a", name="A", formatted_address="Q1", types=["cafe"],
                   geometry={"location": {"lat": 10.77, "lng": 106.69}}, opening_hours={"open_now": True})
        with patch.object(maps, "_get_json", return_value={"result": raw}):
            result = maps.place_detail("a")
        self.assertEqual(result["provider_details"], raw)
        self.assertTrue(complete_place(result))

    def test_gateway_returns_search_pool_without_overloading_planner(self):
        import os
        from types import SimpleNamespace
        with patch.dict(os.environ, SR_CACHE=":memory:"):
            from gateway.app import SmartRouteGateway
            gateway = SmartRouteGateway()
        try:
            sample = gateway.sample()[1]
            request = dict(sample["request"], budget_mode="FLEXIBLE")
            template = sample["places"][0]
            places = [dict(template, id=str(i), place_id=str(i),
                           lat=request["start_lat"], lng=request["start_lng"]) for i in range(50)]
            with patch.object(gateway.maps, "search_candidates", return_value=places), \
                    patch("gateway.app.run_plan", return_value=SimpleNamespace(
                        body={"status": "FALLBACK", "reason": "NO_ROUTE"})) as planner:
                body = gateway.plan(dict(request=request, travel_minutes=[]))[1]
            self.assertEqual(len(body["search_results"]), 50)
            self.assertEqual(body["search_summary"]["received"], 50)
            self.assertEqual(len(planner.call_args.args[0]["places"]), 50)
        finally:
            gateway.maps.cache.db.close()

    def test_reject_bad_categories(self):
        for bad in ("food", [dict(tag="unknown")], [dict(tag="food", dish=123)]):
            with self.assertRaises(ValueError):
                normalize_categories(bad)


if __name__ == "__main__":
    unittest.main()
