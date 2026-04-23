#pragma once
#include <string>
#include <vector>
#include "client.h"
#include "../config/config.h"

// Return all UIDs present in folder as sorted uint32 list
std::vector<uint32_t> imap_list_uids(const ImapConn& conn,
                                      const std::string& folder,
                                      const RetryConfig& retry);

// Mark UID as \Deleted and EXPUNGE
void imap_delete_uid(const ImapConn& conn,
                     const std::string& folder,
                     uint32_t uid,
                     const RetryConfig& retry);
