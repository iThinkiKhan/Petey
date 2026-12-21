import os

import psycopg
from fastapi import FastAPI

from app.petey import router as petey_router

app = FastAPI(
    title="Local AI Core",
    version="0.2.0",
)

app.include_router(petey_router)


def db_connection():
    return psycopg.connect(
        host=os.environ["DB_HOST"],
        port=os.environ["DB_PORT"],
        dbname=os.environ["DB_NAME"],
        user=os.environ["DB_USER"],
        password=os.environ["DB_PASSWORD"],
    )


@app.get("/")
def root():
    return {
        "name": "Local AI",
        "role": "personal AI core",
        "status": "online",
        "version": "0.2.0",
    }


@app.get("/admin/health")
def admin_health():
    with db_connection() as conn:
        with conn.cursor() as cur:
            cur.execute(
                """
                SELECT
                    current_database(),
                    current_user,
                    extversion
                FROM pg_extension
                WHERE extname = 'vector';
                """
            )
            row = cur.fetchone()

    return {
        "status": "healthy",
        "database": row[0],
        "database_user": row[1],
        "pgvector": row[2],
    }
