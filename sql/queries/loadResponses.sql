SELECT id,
  encode(public.pgp_sym_decrypt_bytea(url, $2), 'hex'),
  COALESCE(scheme, ''), COALESCE(status_code, 0), COALESCE(request_time, 0),
  COALESCE(encode(public.pgp_sym_decrypt_bytea(encrypted_content_type, $2), 'hex'), ''),
  COALESCE(encode(public.pgp_sym_decrypt_bytea(headers, $2), 'hex'), ''),
  COALESCE(encode(public.pgp_sym_decrypt_bytea(body, $2), 'hex'), ''),
  COALESCE(encode(public.pgp_sym_decrypt_bytea(error, $2), 'hex'), ''),
  truncated, tls_error, depth
FROM kea.responses
WHERE scan_id = $1::integer
ORDER BY id;
