"""Cache dữ liệu tra cứu. Không ghi khóa API, nội dung chat hay URL có khóa."""
import atexit
import json
import sqlite3
import threading
import time
import unicodedata
from pathlib import Path


def normalize(value):
    plain = unicodedata.normalize("NFD", value.casefold().replace("đ", "d"))
    return " ".join("".join(c for c in plain if not unicodedata.combining(c)).split())


class Trie:
    def __init__(self):
        self.children = {}
        self.ids = []

    def insert(self, name, pid):
        node = self
        for char in normalize(name):
            if char not in node.children:
                node.children[char] = Trie()
            node = node.children[char]
            if len(node.ids) < 8 and pid not in node.ids:
                node.ids.append(pid)

    def prefix(self, text):
        node = self
        for char in normalize(text):
            node = node.children.get(char)
            if node is None:
                return []
        return node.ids.copy()


class Cache:
    def __init__(self, path):
        self.lock = threading.RLock()
        Path(path).parent.mkdir(parents=True, exist_ok=True)
        self.db = sqlite3.connect(path, check_same_thread=False, timeout=5)
        atexit.register(self.db.close)
        with self.db:
            self.db.execute("CREATE TABLE IF NOT EXISTS cache (key TEXT PRIMARY KEY, value TEXT, expiry REAL)")
        self.version = 0
        self.rebuild()

    def rebuild(self):
        with self.lock, self.db:
            self.db.execute("DELETE FROM cache WHERE expiry<=?", (time.time(),))
            self.version += 1
            self.trie = Trie()
            for key, value in self.db.execute("SELECT key,value FROM cache WHERE key LIKE 'place:%' ORDER BY expiry DESC"):
                self.trie.insert(json.loads(value)["name"], key[6:])

    def get(self, key):
        with self.lock:
            row = self.db.execute("SELECT value FROM cache WHERE key=? AND expiry>?", (key, time.time())).fetchone()
            return json.loads(row[0]) if row else None

    def put(self, key, obj, ttl):
        with self.lock, self.db:
            self.db.execute("INSERT OR REPLACE INTO cache VALUES (?,?,?)",
                            (key, json.dumps(obj, ensure_ascii=False), time.time() + ttl))
            if key.startswith("place:"):
                self.version += 1
                self.trie.insert(obj["name"], key[6:])

    def suggest(self, text):
        with self.lock:
            items = [self.get("place:" + pid) for pid in self.trie.prefix(text)]
            return [item for item in items if item and normalize(item["name"]).startswith(normalize(text))]
