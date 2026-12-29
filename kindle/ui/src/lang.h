/* UI translations. French strings are the keys; English is the second language. */
#ifndef LANG_H
#define LANG_H

/* lang: 0 = French (returns the French text as is), 1 = English.
 * Unknown strings are returned unchanged. */
const char *tr_lang(int lang, const char *fr);

#endif
