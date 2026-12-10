SELECT public.pgp_sym_decrypt(encrypted_key, $1)
FROM kea.storage_key
WHERE id = 1;
