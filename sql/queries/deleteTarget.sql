DELETE FROM kea.targets
WHERE id = $1
RETURNING id;
