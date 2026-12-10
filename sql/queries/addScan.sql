INSERT INTO kea.scans (
  target_id, target_name, target_url, started_at, finished_at, status,
  depth, timeout, max_pages, delay, active, active_requests, scan_error
)
VALUES (
  (SELECT id FROM kea.targets WHERE id = $1::integer),
  public.pgp_sym_encrypt($2, $12, 'cipher-algo=aes256'),
  public.pgp_sym_encrypt($3, $12, 'cipher-algo=aes256'),
  $4::timestamptz, NOW(), $5, $6::integer, $7::integer, $8::integer,
  $9::integer, $10::boolean, $11::integer,
  public.pgp_sym_encrypt_bytea(decode($13, 'hex'), $12, 'cipher-algo=aes256')
)
RETURNING id;
