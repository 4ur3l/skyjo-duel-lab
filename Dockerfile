FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends g++ make && rm -rf /var/lib/apt/lists/*
WORKDIR /app
COPY Makefile .
COPY src/ src/
COPY archive/ archive/
RUN make build/play_engine

FROM python:3.13-slim-bookworm
WORKDIR /app
COPY --from=build /app/build/play_engine build/play_engine
COPY scripts/play_server.py scripts/play_analytics.py scripts/
COPY play/ play/
USER 65534:65534
CMD ["python3", "-u", "scripts/play_server.py", "--host", "0.0.0.0"]
