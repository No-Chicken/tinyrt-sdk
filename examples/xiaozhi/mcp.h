#ifndef XIAOZHI_MCP_H
#define XIAOZHI_MCP_H
#include "json.h"
bool mcp_reply(json_value_t envelope,const char *session,writer_t *out);
#endif
