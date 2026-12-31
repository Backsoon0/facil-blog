# Stage 1: Build native C binary (pin both stages to bookworm to match glibc)
FROM gcc:13-bookworm AS builder

WORKDIR /src

COPY Makefile ./
COPY src ./src
COPY third_party ./third_party

# Disable OpenSSL auto-detection (Cloud Run terminates TLS at the edge)
RUN make CFLAGS="-std=c11 -O2 -DFIO_NO_TLS -Wall -Wextra -Wno-unused-function -Wno-unused-parameter -MMD -MP -Isrc -Ithird_party -Ithird_party/md4c" && strip blog

# Stage 2: Minimal runtime image
FROM debian:bookworm-slim AS runtime

RUN groupadd --system blog \
  && useradd --system --gid blog --home-dir /app --no-create-home --shell /usr/sbin/nologin blog

WORKDIR /app

COPY --from=builder /src/blog ./blog
COPY config.json ./config.json
COPY content ./content
COPY public ./public

# facil.io compress_static writes runtime *.br / *.gz cache files under public/
RUN chmod 0755 /app/blog && chown -R blog:blog /app/public

USER blog

ENV PORT=8080 \
    THREADS=1

EXPOSE 8080

# Use exec so SIGTERM is delivered directly to the blog process on scale-down
CMD ["sh", "-c", "exec ./blog -b 0.0.0.0 -p \"${PORT:-8080}\" -t \"${THREADS:-1}\""]
