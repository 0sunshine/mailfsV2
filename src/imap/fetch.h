#pragma once
#include <string>
#include <vector>
#include <functional>
#include "client.h"
#include "../config/config.h"

// Fetch the raw RFC-2822 body of a single message identified by UID.
// Returns the raw bytes of the entire message.
std::vector<uint8_t> imap_fetch_message(const ImapConn& conn,
                                         const std::string& folder,
                                         uint32_t uid,
                                         const RetryConfig& retry);

// Fetch only the text/plain body part (metadata) of a message by UID.
std::string imap_fetch_body_text(const ImapConn& conn,
                                  const std::string& folder,
                                  uint32_t uid,
                                  const RetryConfig& retry);
