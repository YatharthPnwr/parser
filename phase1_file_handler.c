#include "compiler.h"

/*
 * read_file — Phase 1
 * Opens the given Python source file and reads it line-by-line
 * into the global source[][] array.
 * Each line's trailing newline is stripped.
 * Sets total_lines to the number of lines read.
 */
void read_file(const char *filename) {
    FILE *fp;
    char *newline;

    /* Try to open the file for reading */
    fp = fopen(filename, "r");
    if (fp == NULL) {
        fprintf(stderr, "[Phase 1] ERROR: Cannot open file '%s'\n", filename);
        exit(1);
    }

    total_lines = 0;

    /* Read lines one by one until EOF or we hit the max */
    while (total_lines < MAX_LINES &&
           fgets(source[total_lines], MAX_LINE_LEN, fp) != NULL) {

        /* Strip the trailing newline character if present */
        newline = strchr(source[total_lines], '\n');
        if (newline != NULL) {
            *newline = '\0';
        }

        total_lines++;
    }

    fclose(fp);

    fprintf(stderr, "[Phase 1] Successfully read %d lines from '%s'\n",
           total_lines, filename);
}
