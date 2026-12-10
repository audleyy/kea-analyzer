INSERT INTO kea.targets (name, url)
VALUES (
  public.pgp_sym_encrypt($1, $3, 'cipher-algo=aes256'),
  public.pgp_sym_encrypt($2, $3, 'cipher-algo=aes256')
)
RETURNING id;
