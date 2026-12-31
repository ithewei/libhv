#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "FileCache.h"

int main() {
    const char header[] = "HTTP/1.1 200 OK\r\n\r\n";
    const int header_len = sizeof(header) - 1;

    // HEAD caches the stat of the file without reading its content
    file_cache_t fc;
    memset(&fc.st, 0, sizeof(fc.st));
    fc.st.st_mode = S_IFREG;
    fc.st.st_size = 0;
    assert(!fc.is_complete());
    printf("empty file not read yet\n");

    fc.resize_buf(0);
    assert(fc.is_complete());
    assert(fc.prepend_header(header, header_len));
    assert(fc.httpbuf.len == (size_t)header_len);
    assert(memcmp(fc.httpbuf.base, header, header_len) == 0);
    printf("empty file read\n");

    return 0;
}
