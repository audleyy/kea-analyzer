INSERT INTO kea.responses (
  scan_id, url, scheme, status_code, request_time, encrypted_content_type,
  headers, body, error, truncated, tls_error, depth
)
VALUES (
  $1::integer,
  public.pgp_sym_encrypt_bytea(decode($2, 'hex'), $13, 'cipher-algo=aes256'),
  $3, $4::integer, $5::double precision,
  public.pgp_sym_encrypt_bytea(decode($6, 'hex'), $13, 'cipher-algo=aes256'),
  public.pgp_sym_encrypt_bytea(decode($7, 'hex'), $13, 'cipher-algo=aes256'),
  public.pgp_sym_encrypt_bytea(decode($8, 'hex'), $13, 'cipher-algo=aes256'),
  public.pgp_sym_encrypt_bytea(decode($9, 'hex'), $13, 'cipher-algo=aes256'),
  $10::boolean, $11::boolean, $12::integer
)
RETURNING id;
