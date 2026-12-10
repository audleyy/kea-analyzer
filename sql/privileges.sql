REVOKE ALL ON DATABASE kea_analyzer FROM PUBLIC;

GRANT CONNECT ON DATABASE kea_analyzer TO :"app_role";

REVOKE CREATE ON SCHEMA public FROM PUBLIC;

GRANT USAGE ON SCHEMA kea TO :"app_role";
GRANT USAGE ON SCHEMA public TO :"app_role";


GRANT SELECT, INSERT ON kea.storage_config TO :"app_role";
GRANT SELECT, INSERT ON kea.storage_key TO :"app_role";

GRANT SELECT, INSERT, UPDATE, DELETE
ON kea.targets TO :"app_role";

GRANT SELECT, INSERT
ON kea.scans TO :"app_role";

GRANT UPDATE (status, finished_at)
ON kea.scans TO :"app_role";

GRANT SELECT, INSERT
ON kea.responses, kea.findings TO :"app_role";


GRANT USAGE ON ALL SEQUENCES
IN SCHEMA kea TO :"app_role";


ALTER DATABASE kea_analyzer
SET log_parameter_max_length = 0;

ALTER DATABASE kea_analyzer
SET log_parameter_max_length_on_error = 0;
