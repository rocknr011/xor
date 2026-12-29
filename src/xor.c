#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <getopt.h>
#include <sys/stat.h>

#define MAX_KEY_LENGTH 64

static const char *ENVIRONMENT_KEY_VAR = "XOR_KEY";

static char *get_key_from_file(const char *key_fn, char *buf, size_t buf_len)
{
    FILE *fk = fopen(key_fn, "rb");
    if (fk == NULL) {
        fprintf(stderr, "Unable to open key file '%s': %s\n",
                key_fn, strerror(errno));
        return NULL;
    }

    memset(buf, 0, buf_len);
    if (fgets(buf, (int)buf_len, fk) == NULL) {
        fprintf(stderr, "Unable to read key from '%s'%s%s\n", key_fn,
                ferror(fk) ? ": " : "",
                ferror(fk) ? strerror(errno) : " (empty file)");
        fclose(fk);
        return NULL;
    }
    fclose(fk);

    buf[strcspn(buf, "\r\n")] = '\0';
    if (buf[0] == '\0') {
        fprintf(stderr, "Key file '%s' contains an empty key\n", key_fn);
        return NULL;
    }
    return buf;
}

int main(int argc, char **argv)
{
    const char *ifn = NULL, *ofn = NULL, *kfn = NULL;
    const char *key;
    char key_buf[MAX_KEY_LENGTH];
    FILE *fi = stdin, *fo = stdout;
    int status = EXIT_SUCCESS;

    const char *usage =
        "Usage: xor [options]\n\n"
        "  -h, --help       Show help message and quit.\n"
        "  -i, --in-file    Specify source file ('-' for stdin).\n"
        "  -o, --out-file   Specify output file.\n"
        "  -k, --key-file   Specify file containing XOR key.\n\n";

    static const struct option long_options[] = {
        {"help",     no_argument,       NULL, 'h'},
        {"in-file",  required_argument, NULL, 'i'},
        {"out-file", required_argument, NULL, 'o'},
        {"key-file", required_argument, NULL, 'k'},
        {0, 0, 0, 0}
    };

    int c;
    while ((c = getopt_long(argc, argv, "hi:o:k:",
                            long_options, NULL)) != -1) {
        switch (c) {
        case 'h': printf("%s", usage); return EXIT_SUCCESS;
        case 'i': ifn = optarg; break;
        case 'o': ofn = optarg; break;
        case 'k': kfn = optarg; break;
        default:  fprintf(stderr, "%s", usage); return EXIT_FAILURE;
        }
    }
    if (optind < argc) {
        fprintf(stderr, "Unexpected argument: %s\n%s", argv[optind], usage);
        return EXIT_FAILURE;
    }

    key = getenv(ENVIRONMENT_KEY_VAR);
    if (key == NULL) {
        if (kfn == NULL) {
            fprintf(stderr, "Key %s not found and no key file specified\n%s",
                    ENVIRONMENT_KEY_VAR, usage);
            return 1;
        }
        if (get_key_from_file(kfn, key_buf, sizeof(key_buf)) == NULL) {
            return 4;
        }
        key = key_buf;
    }

    size_t key_len = strlen(key);
    if (key_len == 0) {
        fprintf(stderr, "XOR key must not be empty\n");
        return 1;
    }

    int input_from_stdin = (ifn == NULL || strcmp(ifn, "-") == 0);

    /* Refuse in-place processing: opening the same file for writing would
       truncate the input. This also prevents a deadlock on FIFOs. */
    if (!input_from_stdin && ofn != NULL) {
        struct stat si, so;
        if (stat(ifn, &si) == 0 && stat(ofn, &so) == 0 &&
            si.st_dev == so.st_dev && si.st_ino == so.st_ino) {
            fprintf(stderr, "Input and output refer to the same file\n");
            return 2;
        }
    }

    if (!input_from_stdin) {
        fi = fopen(ifn, "rb");
        if (fi == NULL) {
            fprintf(stderr, "Unable to open input file '%s': %s\n",
                    ifn, strerror(errno));
            return 2;
        }
    }

    if (ofn != NULL) {
        fo = fopen(ofn, "wb");
        if (fo == NULL) {
            fprintf(stderr, "Unable to open output file '%s': %s\n",
                    ofn, strerror(errno));
            if (fi != stdin) fclose(fi);
            return 3;
        }
    }

    unsigned char inbuf[4096];
    size_t pos = 0;
    size_t n;

    while ((n = fread(inbuf, 1, sizeof(inbuf), fi)) > 0) {
        for (size_t i = 0; i < n; ++i) {
            inbuf[i] ^= (unsigned char)key[pos];
            if (++pos == key_len) {
                pos = 0;
            }
        }
        if (fwrite(inbuf, 1, n, fo) != n) {
            fprintf(stderr, "Write error: %s\n", strerror(errno));
            status = EXIT_FAILURE;
            break;
        }
    }

    if (status == EXIT_SUCCESS && ferror(fi)) {
        fprintf(stderr, "Read error: %s\n", strerror(errno));
        status = EXIT_FAILURE;
    }
    if (fflush(fo) != 0) {
        fprintf(stderr, "Write error: %s\n", strerror(errno));
        status = EXIT_FAILURE;
    }
    if (fo != stdout && fclose(fo) != 0) {
        fprintf(stderr, "Error closing output file: %s\n", strerror(errno));
        status = EXIT_FAILURE;
    }
    if (fi != stdin && fclose(fi) != 0) {
        fprintf(stderr, "Error closing input file: %s\n", strerror(errno));
        status = EXIT_FAILURE;
    }

    return status;
}
