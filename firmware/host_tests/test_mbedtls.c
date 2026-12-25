#include <assert.h>
#include <mbedtls/version.h>

_Static_assert(MBEDTLS_VERSION_MAJOR == 3, "ESP-IDF 5.5.3 uses mbedTLS 3");

int main(void)
{
    assert(0);
    return 0;
}
