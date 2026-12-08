#include "../src/connection_timestamp.h"

static_assert(contactIsRecent(contactTimestamp(1000), 1000, 3000), "even timestamp is current");
static_assert(contactIsRecent(contactTimestamp(1001), 1001, 3000), "odd timestamp is current");
static_assert(!contactIsRecent(0, 1000, 3000), "no contact is offline");
static_assert(contactIsRecent(contactTimestamp(1000), 3999, 3000), "contact before timeout");
static_assert(!contactIsRecent(contactTimestamp(1000), 4000, 3000), "contact at timeout");
static_assert(contactIsRecent(contactTimestamp(UINT32_MAX), 0, 3000), "rollover stays online");
static_assert(contactIsRecent(contactTimestamp(0), 0, 3000), "contact at rollover stays online");
static_assert(!contactIsRecent(contactTimestamp(0), 2999, 3000), "rollover contact expires");
