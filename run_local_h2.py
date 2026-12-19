"""Run the standalone SmartRoute gateway using this folder's local configuration."""
import os
from pathlib import Path

root = Path(__file__).resolve().parent
os.chdir(root)
from gateway import app

if __name__ == "__main__":
    app.main()
