SELECT s.id, COALESCE(s.target_id, 0),
  public.pgp_sym_decrypt(s.target_name, $1),
  public.pgp_sym_decrypt(s.target_url, $1),
  to_char(s.started_at AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI:SS'),
  COALESCE(to_char(s.finished_at AT TIME ZONE 'UTC', 'YYYY-MM-DD HH24:MI:SS'), ''),
  s.status, s.depth, s.timeout, s.max_pages, s.delay, s.active, s.active_requests,
  (SELECT count(*) FROM kea.responses r WHERE r.scan_id = s.id),
  (SELECT count(*) FROM kea.findings f
    JOIN kea.responses r ON r.id = f.response_id WHERE r.scan_id = s.id)
FROM kea.scans s
ORDER BY s.id DESC
LIMIT 200;
