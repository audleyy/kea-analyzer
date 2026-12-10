UPDATE kea.targets
SET name = public.pgp_sym_encrypt($2, $4, 'cipher-algo=aes256'),
    url = public.pgp_sym_encrypt($3, $4, 'cipher-algo=aes256')
WHERE id = $1
RETURNING id;
