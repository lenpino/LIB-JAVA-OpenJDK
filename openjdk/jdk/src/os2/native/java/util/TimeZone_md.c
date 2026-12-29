/* Resolve TZ using the existing Java zone database and kLIBC offset. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "TimeZone_md.h"

char *getGMTOffsetID(void)
{
    long offset;
    char sign, id[24];

    tzset();
    offset = timezone;
    if (offset == 0)
        return strdup("GMT");
    sign = offset > 0 ? '-' : '+';
    if (offset < 0)
        offset = -offset;
    snprintf(id, sizeof(id), "GMT%c%02ld:%02ld", sign, offset / 3600, offset % 3600 / 60);
    return strdup(id);
}

char *findJavaTZ_md(const char *java_home_dir, const char *region)
{
    const char *tz = getenv("TZ");
    if (tz != NULL && *tz == ':')
        ++tz;
    return tz != NULL && *tz != '\0' ? strdup(tz) : getGMTOffsetID();
}
