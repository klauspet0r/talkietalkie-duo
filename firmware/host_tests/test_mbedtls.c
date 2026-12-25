#include <assert.h>
#include <mbedtls/version.h>

_Static_assert(MBEDTLS_VERSION_MAJOR == 3, "ESP-IDF 5.5.3 uses mbedTLS 3");

int main(void)
{
    assert(mbedtls_version_get_number() == MBEDTLS_VERSION_NUMBER);
    return 0;
}
