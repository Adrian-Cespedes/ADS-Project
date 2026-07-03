"""FastAPI backend for the pangenome marker scanner.

Serves the static single-page frontend and exposes the C++ engine as JSON. Run:

    uvicorn app.server:app --reload      # from the repo root

Environment:
    RINDEX_CORPUS   path to the corpus to load (default: data/demo_pangenome.txt)
"""
from __future__ import annotations

import csv
import json
import os

from fastapi import FastAPI, HTTPException
from fastapi.responses import FileResponse
from fastapi.staticfiles import StaticFiles
from pydantic import BaseModel

from app.index_server import IndexServer

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STATIC = os.path.join(os.path.dirname(__file__), "static")
DEFAULT_CORPUS = os.environ.get(
    "RINDEX_CORPUS", os.path.join(ROOT, "data", "demo_pangenome.txt"))
SPACE_CSV = os.path.join(ROOT, "bench", "space_demo.csv")
MARKERS = os.path.join(ROOT, "data", "markers.json")

app = FastAPI(title="Pangenome marker scanner")

_server: IndexServer | None = None


def get_server() -> IndexServer:
    global _server
    if _server is None:
        _server = IndexServer(DEFAULT_CORPUS)
    return _server


@app.on_event("startup")
def _startup():
    # Build the index up front so the first query is instant.
    get_server()


@app.on_event("shutdown")
def _shutdown():
    if _server is not None:
        _server.close()


# -- API ---------------------------------------------------------------------
class PatternIn(BaseModel):
    pattern: str


class ApproxIn(BaseModel):
    pattern: str
    k: int = 1


@app.get("/api/state")
def api_state():
    return get_server().state()


@app.get("/api/markers")
def api_markers():
    with open(MARKERS) as f:
        return json.load(f)


@app.get("/api/space")
def api_space():
    rows = []
    if os.path.exists(SPACE_CSV):
        with open(SPACE_CSV) as f:
            for r in csv.DictReader(f):
                rows.append({k: (int(v) if v.isdigit() else v) for k, v in r.items()})
    return {"rows": rows}


def _validate(pattern: str) -> str:
    p = pattern.strip().upper()
    if not p:
        raise HTTPException(400, "empty pattern")
    if len(p) > 5000:
        raise HTTPException(400, "pattern too long")
    return p


@app.post("/api/trace")
def api_trace(inp: PatternIn):
    return get_server().trace(_validate(inp.pattern))


@app.post("/api/query")
def api_query(inp: PatternIn):
    return get_server().query(_validate(inp.pattern))


@app.post("/api/approx")
def api_approx(inp: ApproxIn):
    k = max(0, min(inp.k, 3))
    return get_server().approx(_validate(inp.pattern), k)


# -- static frontend ---------------------------------------------------------
@app.get("/")
def index():
    return FileResponse(os.path.join(STATIC, "index.html"))


app.mount("/", StaticFiles(directory=STATIC), name="static")
