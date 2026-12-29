/* EPUB and plain text loader for books downloaded into the library. */
#ifndef EPUB_H
#define EPUB_H

#include <stddef.h>

/* Loads an EPUB (ZIP + XHTML) or TXT file and splits it into chapters.
 * Returns the chapter count (>= 1) and stores malloc'd chapter strings in
 * *chapters and their count in *count. Returns -1 when the file cannot be
 * read or holds no text. */
int epub_load_file(const char *path, char ***chapters, int *count);

/* Same as epub_load_file, also returning one title per chapter (malloc'd strings,
 * empty when the file has no heading). titles may be NULL. */
int epub_load_book(const char *path, char ***chapters, char ***titles, int *count);

/* Frees the chapters (and titles, when non-NULL) returned by epub_load_book. */
void epub_free(char **chapters, int count);
void epub_free_titles(char **titles, int count);

/* Extracts the cover image bytes of an EPUB (malloc'd; caller frees).
 * Returns 1 when found. */
int epub_cover(const char *path, unsigned char **out, size_t *out_len);

/* Reads the EPUB metadata (dc:title, dc:creator, dc:language) as plain UTF-8.
 * Buffers are emptied when a field is missing. Returns 1 when anything was found. */
int epub_meta(const char *path, char *title, size_t tn, char *author, size_t an, char *lang, size_t ln);

/* MOBI/AZW3 comic pages: fills records[] with the PDB image record index of
 * each page, in reading order. Returns the page count (0 when not a comic). */
int mobi_comic_pages(const char *path, int *records, int max_records);

/* Reads one image record (JPEG/PNG/GIF bytes, malloc'd; caller frees). */
int mobi_image_record(const char *path, int record, unsigned char **out, size_t *out_len);

/* Extracts the cover image bytes of a MOBI/AZW/AZW3 book (malloc'd; caller frees). */
int mobi_cover(const char *path, unsigned char **out, size_t *out_len);

#endif
