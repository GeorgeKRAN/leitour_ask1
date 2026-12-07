#include "hash.h"
//Hash function for creating the checksum
unsigned long hash(const char *s)
{
    unsigned long h = 5381;
    int c;
    while ((c = (unsigned char)*s++) != 0)
        h = h * 33 + c;
    return h;
}
