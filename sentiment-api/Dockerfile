FROM python:3.15-slim

# curl für den Healthcheck; alle Abhängigkeiten sind Binary-Wheels.
RUN apt-get update && apt-get install -y --no-install-recommends curl && rm -rf /var/lib/apt/lists/*

WORKDIR /app

COPY requirements.txt .

RUN pip install --no-cache-dir -r requirements.txt

COPY . .

ENV PYTHONUNBUFFERED=1

EXPOSE 6237

# Im Image, damit der Healthcheck auch ohne Eintrag in der Compose-Datei greift.
# /api/live statt /api/health: eine veraltete Analyse nähme sonst die ganze API aus dem Routing.
HEALTHCHECK --interval=60s --timeout=10s --start-period=60s --retries=3 \
  CMD curl -fsS -o /dev/null http://localhost:6237/api/live || exit 1

# Gunicorn mit einem Worker (-w 1) damit Background Worker genau einmal laeuft
CMD ["gunicorn", "-w", "1", "--threads", "4", "-b", "0.0.0.0:6237", "--timeout", "120", "--access-logfile", "-", "app:app"]
