#include "typedef.h"

#define OFFSET(a) out_off(#a, &(a))
#define OFFSET_P(a) out_off(#a, (a))


void out_off(const char *a, void *d)
{
    char buf[128];
    memset(buf, 0, sizeof(buf));
    char *p = buf;
    while (*a) {
        if (*a == '-') {
            *p = '_';
        } else if (*a == '>') {
            p--;
        } else {
            *p = *a;
        }
        p++;
        a++;
    }
    printf("#define %s \t\t0x%08x\n", buf, d);
}

int main(int argc, char **argv)
{
    OFFSET_P(OTA_CODE_BEGIN);
    return 0;
}

