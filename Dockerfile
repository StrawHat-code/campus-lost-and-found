# Stage 1: Build the C++ application
FROM debian:bookworm-slim AS builder

RUN apt-get update && apt-get install -y --no-install-recommends \
    build-essential \
    cmake \
    libpq-dev \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY . .

RUN cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
RUN cmake --build build --parallel 2


# Stage 2: Run the application
FROM debian:bookworm-slim

RUN apt-get update && apt-get install -y --no-install-recommends \
    libpq5 \
    tzdata \
    && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY --from=builder /app/build/campus_lost_found_server .
COPY frontend/ ./frontend/
COPY data/ ./data/

ENV TZ=Asia/Tashkent

EXPOSE 8080

CMD ["./campus_lost_found_server"]
