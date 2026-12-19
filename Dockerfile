# Stage 1: Build C++17 Core binaries for Linux
FROM debian:bookworm-slim AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    g++ cmake ninja-build python3 \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /src
COPY CMakeLists.txt ./
COPY core ./core
COPY bridge ./bridge
COPY tests ./tests

RUN cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DSR_H2=ON \
    && cmake --build build --target smartroute manual_cli local_graph place_index --parallel 4

# Stage 2: Lightweight Python runtime (same Debian Bookworm ABI as builder)
FROM python:3.11-slim-bookworm

ENV PYTHONDONTWRITEBYTECODE=1 \
    PYTHONUNBUFFERED=1 \
    PYTHONUTF8=1 \
    GATEWAY_HOST=0.0.0.0 \
    PORT=8000 \
    SR_H2=ON \
    CORE_EXE=/app/core/bin/smartroute \
    MANUAL_EXE=/app/core/bin/manual_cli

WORKDIR /app

COPY --from=builder /src/build/smartroute /app/core/bin/smartroute
COPY --from=builder /src/build/manual_cli /app/core/bin/manual_cli
COPY --from=builder /src/build/local_graph /app/core/bin/local_graph
COPY --from=builder /src/build/place_index /app/core/bin/place_index

COPY gateway ./gateway
COPY web ./web
COPY core/data/fixtures ./core/data/fixtures
COPY tests/manual/catalog.json ./tests/manual/catalog.json

RUN mkdir -p /app/core/data/manual /app/logs

EXPOSE 8000

CMD ["python", "-u", "-B", "-m", "gateway.app"]
