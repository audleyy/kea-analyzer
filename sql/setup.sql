-- Только новая база. Существующую установщик не изменяет.
SELECT EXISTS (SELECT FROM pg_database WHERE datname = 'kea_analyzer') AS present
\gset
\if :present
  \quit
\endif

SELECT format('CREATE ROLE %I LOGIN', :'account')
WHERE NOT EXISTS (SELECT FROM pg_roles WHERE rolname = :'account')
\gexec

CREATE DATABASE kea_analyzer;
REVOKE CONNECT ON DATABASE kea_analyzer FROM PUBLIC;
\connect kea_analyzer

BEGIN;
\ir schema.sql
GRANT USAGE ON SCHEMA kea TO :"account";
GRANT SELECT, INSERT ON ALL TABLES IN SCHEMA kea TO :"account";
GRANT UPDATE, DELETE ON kea.targets TO :"account";
GRANT USAGE ON ALL SEQUENCES IN SCHEMA kea TO :"account";
GRANT CONNECT ON DATABASE kea_analyzer TO :"account";
COMMIT;
