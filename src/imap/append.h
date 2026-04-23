#pragma once
#include <string>
#include <vector>
#include "client.h"
#include "../config/config.h"

// Append a raw RFC-2822 message (MIME bytes) to folder via IMAP APPEND.
// Returns the UID assigned by the server (via APPENDUID response), or 0 if unavailable.
uint32_t imap_append_message(const ImapConn& conn,
                              const std::string& folder,
                              const std::vector<uint8_t>& raw_mime,
                              const RetryConfig& retry);
