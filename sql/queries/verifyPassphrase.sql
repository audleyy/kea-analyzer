SELECT public.pgp_sym_decrypt_bytea(verification_data, $1) = convert_to('KEA_STORAGE', 'UTF8')
FROM kea.storage_config
WHERE id = 1;