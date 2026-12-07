# bidtool — single-binary C11 CLI
# One file serves both Docker and Podman (no engine-specific bits).
# No secrets, keys, or network access at build or run time.

# Build stage: compile with gcc, same command as the native build.
FROM gcc:13-bookworm AS build
WORKDIR /src
COPY bidtool.c Makefile ./
RUN make

# Final stage: minimal image — the binary plus the bundled sample data.
FROM debian:bookworm-slim
WORKDIR /data
COPY --from=build /src/bidtool /usr/local/bin/bidtool
COPY bids.csv /data/bids.csv
ENTRYPOINT ["bidtool"]
