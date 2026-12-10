SELECT encode(public.pgp_sym_decrypt_bytea(category, $2), 'hex'),
  encode(public.pgp_sym_decrypt_bytea(title, $2), 'hex'),
  encode(public.pgp_sym_decrypt_bytea(evidence, $2), 'hex'), method
FROM kea.findings
WHERE response_id = $1::integer
ORDER BY id;
