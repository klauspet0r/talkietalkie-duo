/* TalkieTalkie Duo. Skeleton: it includes every contract so that CI compiles them. */

#include "board.h"
#include "frame.h"
#include "link.h"
#include "mailbox.h"
#include "settings.h"
#include "voice.h"

#include "esp_app_desc.h"
#include "esp_log.h"

_Static_assert(VOICE_MAX_BYTES + FRAME_HEADER_BYTES + FRAME_TAG_BYTES <= FRAME_MAX_BYTES,
               "a full message must fit into one frame");

void app_main(void)
{
    ESP_LOGI("duo", "TalkieTalkie Duo %s", esp_app_get_description()->version);
}
