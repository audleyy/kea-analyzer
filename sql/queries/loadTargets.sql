SELECT id,
  public.pgp_sym_decrypt(name, $1),
  public.pgp_sym_decrypt(url, $1)
FROM kea.targets
ORDER BY id;
