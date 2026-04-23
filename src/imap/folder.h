#pragma once
#include <string>
#include <vector>
#include "client.h"
#include "../config/config.h"

// Create folder if it doesn't exist. Silently ignores "[ALREADYEXISTS]".
void imap_create_folder(const ImapConn& conn, const std::string& folder,
                        const RetryConfig& retry);

// List immediate children of parent (empty = root). Returns folder names.
std::vector<std::string> imap_list_folders(const ImapConn& conn,
                                            const std::string& parent,
                                            const RetryConfig& retry);
