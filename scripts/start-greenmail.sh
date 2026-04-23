#!/usr/bin/env bash
set -e
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
docker compose -f "$SCRIPT_DIR/../docker/greenmail/docker-compose.test.yml" up -d

echo "Waiting for Greenmail IMAPS on port 3993..."
for i in $(seq 1 30); do
    if nc -z localhost 3993 2>/dev/null; then
        echo "Greenmail is ready."
        exit 0
    fi
    sleep 1
done
echo "ERROR: Greenmail did not start within 30 seconds" >&2
exit 1
