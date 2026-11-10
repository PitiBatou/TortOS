/* RikuGame: display settings kept per output. See src/rikugame_output.h. */
#include <stdio.h>

#include "platform.h"
#include "rikugame_output.h"

bool rg_setting_get(db *d, const char *key, char *out, size_t n)
{
	char k[160];

	snprintf(k, sizeof k, "%s", key);
	if (!plat_output_key(k, sizeof k)) return db_get_str(d, key, out, n, NULL);
	if (db_get_str(d, k, out, n, NULL)) return true;
	return plat_output_default(key, out, n);
}

void rg_setting_key(char *key, size_t n)
{
	plat_output_key(key, n);
}
