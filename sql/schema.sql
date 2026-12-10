CREATE SCHEMA IF NOT EXISTS kea;

CREATE EXTENSION IF NOT EXISTS pgcrypto WITH SCHEMA public;


CREATE TABLE IF NOT EXISTS kea.storage_config (
  id INTEGER PRIMARY KEY CHECK (id = 1),
  verification_data BYTEA NOT NULL
);


CREATE TABLE IF NOT EXISTS kea.storage_key (
  id INTEGER PRIMARY KEY REFERENCES kea.storage_config(id) CHECK (id = 1),
  encrypted_key BYTEA NOT NULL
);


CREATE TABLE IF NOT EXISTS kea.targets (
  id SERIAL PRIMARY KEY,
  name BYTEA NOT NULL,
  url BYTEA NOT NULL
);


CREATE TABLE IF NOT EXISTS kea.scans (
  id SERIAL PRIMARY KEY,
  target_id INTEGER REFERENCES kea.targets(id) ON DELETE SET NULL,

  target_name BYTEA NOT NULL,
  target_url BYTEA NOT NULL,

  started_at TIMESTAMPTZ NOT NULL DEFAULT NOW(),
  finished_at TIMESTAMPTZ,

  status TEXT NOT NULL,
  depth INTEGER NOT NULL CHECK (depth BETWEEN 0 AND 5),
  timeout INTEGER NOT NULL CHECK (timeout BETWEEN 1 AND 60),
  max_pages INTEGER NOT NULL CHECK (max_pages > 0)
);


CREATE TABLE IF NOT EXISTS kea.responses (
  id SERIAL PRIMARY KEY,
  scan_id INTEGER NOT NULL REFERENCES kea.scans(id),

  url BYTEA NOT NULL,
  scheme TEXT,
  status_code INTEGER,
  request_time DOUBLE PRECISION,
  content_type TEXT,

  headers BYTEA,
  body BYTEA,
  error BYTEA,

  truncated BOOLEAN NOT NULL DEFAULT FALSE,
  tls_error BOOLEAN NOT NULL DEFAULT FALSE
);


CREATE TABLE IF NOT EXISTS kea.findings (
  id SERIAL PRIMARY KEY,
  response_id INTEGER NOT NULL REFERENCES kea.responses(id),

  category BYTEA NOT NULL,
  title BYTEA NOT NULL,
  evidence BYTEA NOT NULL
);

-- Дополнительные поля истории для уже созданных баз данных.
ALTER TABLE kea.scans
  ADD COLUMN IF NOT EXISTS delay INTEGER NOT NULL DEFAULT 300 CHECK (delay BETWEEN 250 AND 5000),
  ADD COLUMN IF NOT EXISTS active BOOLEAN NOT NULL DEFAULT FALSE,
  ADD COLUMN IF NOT EXISTS active_requests INTEGER NOT NULL DEFAULT 0 CHECK (active_requests >= 0),
  ADD COLUMN IF NOT EXISTS scan_error BYTEA;

ALTER TABLE kea.responses
  ADD COLUMN IF NOT EXISTS depth INTEGER NOT NULL DEFAULT 0 CHECK (depth BETWEEN 0 AND 5),
  ADD COLUMN IF NOT EXISTS encrypted_content_type BYTEA;

ALTER TABLE kea.findings
  ADD COLUMN IF NOT EXISTS method TEXT NOT NULL DEFAULT 'Пассивный';

CREATE INDEX IF NOT EXISTS responses_scan_id_idx ON kea.responses (scan_id);
CREATE INDEX IF NOT EXISTS findings_response_id_idx ON kea.findings (response_id);
