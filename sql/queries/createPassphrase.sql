INSERT INTO kea.storage_config (id, verification_data)
VALUES (
  1,
  public.pgp_sym_encrypt('KEA_STORAGE_V1', $1, 'cipher-algo=aes256')
)
ON CONFLICT (id) DO NOTHING
RETURNING id;