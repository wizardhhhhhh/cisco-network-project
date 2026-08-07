[README.md](https://github.com/user-attachments/files/30808577/README.md)
# Chrono Rift

A multiplayer, multi-process game built with a client-server architecture. The game runs inside a Docker container and is split into three components — an **arbiter** (game/session coordinator) and two client roles, **hip** and **asp** — that communicate with each other while the arbiter manages the session.

## Project Structure

```
.
├── arbiter/            # Coordinator process — manages the game session
├── asp/                # Client process (role: asp)
├── hip/                # Client process (role: hip)
├── Dockerfile           # Container build definition
├── Makefile             # Build instructions
├── requirements.txt      # Dependencies
└── shared.h              # Shared definitions used across components
```

## Requirements

- [Docker](https://www.docker.com/) installed and running
- Three terminal windows (one for the arbiter, one for each client)

## Setup & Running

### 1. Build the Docker image

From the project root:

```bash
docker build -t chrono-rift-env .
```

### 2. Terminal 1 — Start the arbiter

```bash
cd path/to/submission
docker run -it --rm -v ${PWD}:/app chrono-rift-env
make clean
make
./arbiter/arbiter
```

Enter the party size when prompted, and leave this terminal running — it hosts the session.

### 3. Terminal 2 — Start the first client (hip)

Open a new terminal:

```bash
cd path/to/submission
docker exec -it $(docker ps -q) bash
./hip/hip
```

### 4. Terminal 3 — Start the second client (asp)

Open another new terminal:

```bash
cd path/to/submission
docker exec -it $(docker ps -q) bash
./asp/asp
```

## Important Notes

- ⚠️ **Only one container should be running at a time.** The `docker exec -it $(docker ps -q) ...` commands attach to whatever single container is active — if more than one is running, `docker ps -q` will return multiple IDs and the command will fail or attach to the wrong container.
- If you hit that error, stop all running containers and start fresh:

  ```bash
  docker stop $(docker ps -q)
  ```

  Then restart from **Terminal 1** above.

## Troubleshooting

| Issue | Fix |
|---|---|
| `docker exec` fails or attaches to wrong container | Run `docker stop $(docker ps -q)`, then restart from Terminal 1 |
| `make` errors | Run `make clean` before `make` to clear stale build artifacts |
| Container exits immediately | Make sure you're using `-it` (interactive + TTY) when running the arbiter |


