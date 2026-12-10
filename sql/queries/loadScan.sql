SELECT status, active_requests,
  COALESCE(encode(public.pgp_sym_decrypt_bytea(scan_error, $2), 'hex'), '')
FROM kea.scans
WHERE id = $1::integer;
