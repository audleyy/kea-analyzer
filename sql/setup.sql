\set ON_ERROR_STOP on

SELECT EXISTS (
  SELECT rolname FROM pg_roles
  WHERE rolname = :'account' AND rolcanlogin = false
) AS login_disabled
\gset

\if :login_disabled
  \quit
\endif

CREATE DATABASE kea_analyzer;
REVOKE CONNECT ON DATABASE kea_analyzer FROM PUBLIC;

\connect kea_analyzer

BEGIN;

SELECT NOT EXISTS (
  SELECT rolname FROM pg_roles
  WHERE rolname = :'account'
) AS role_missing
\gset

\if :role_missing
  CREATE ROLE :"account" LOGIN;
\endif

\ir schema.sql

GRANT CONNECT ON DATABASE kea_analyzer TO :"account";
GRANT USAGE ON SCHEMA kea TO :"account";
GRANT SELECT, INSERT ON ALL TABLES IN SCHEMA kea TO :"account";
GRANT UPDATE, DELETE ON kea.targets TO :"account";
GRANT USAGE ON ALL SEQUENCES IN SCHEMA kea TO :"account";

COMMIT;