INSERT INTO kea.storage_key (id, encrypted_key)
SELECT 1, public.pgp_sym_encrypt(
  encode(public.gen_random_bytes(32), 'hex'), $1, 'cipher-algo=aes256'
)
WHERE EXISTS (SELECT 1 FROM kea.storage_config WHERE id = 1)
  AND NOT EXISTS (SELECT 1 FROM kea.storage_key)
  AND NOT EXISTS (SELECT 1 FROM kea.targets)
  AND NOT EXISTS (SELECT 1 FROM kea.scans)
ON CONFLICT (id) DO NOTHING;
