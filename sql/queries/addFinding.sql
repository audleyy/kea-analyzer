INSERT INTO kea.findings (response_id, category, title, evidence, method)
VALUES (
  $1::integer,
  public.pgp_sym_encrypt_bytea(decode($2, 'hex'), $6, 'cipher-algo=aes256'),
  public.pgp_sym_encrypt_bytea(decode($3, 'hex'), $6, 'cipher-algo=aes256'),
  public.pgp_sym_encrypt_bytea(decode($4, 'hex'), $6, 'cipher-algo=aes256'),
  $5
);
