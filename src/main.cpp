#include <iostream>
#include <string>
#include <cstring>
#include <optional>
#include <filesystem>
#include <algorithm>
#ifdef _WIN32
#  include <windows.h>
#  include <shellapi.h>
#else
#  include <termios.h>
#  include <unistd.h>
#endif

#include "config/config.h"
#include "store/db.h"
#include "store/block_store.h"
#include "store/account_store.h"
#include "imap/client.h"
#include "imap/uid_ops.h"
#include "sync/syncer.h"
#include "upload/uploader.h"
#include "download/downloader.h"
#include "dedup/dedup.h"
#include "http/server.h"
#include "crypto/crypto.h"
#include <nlohmann/json.hpp>

namespace fs = std::filesystem;

// ── Helpers ───────────────────────────────────────────────────────────────────

static void print_usage(const char* prog) {
    std::cout << "Usage: " << prog << " <command> [options]\n"
              << "\nCommands:\n"
              << "  account add   --name <n> --host <h> --port <p> --user <u>\n"
              << "  sync          --account <n> --folder <f>\n"
              << "  upload        --account <n> --folder <f> [--chunk-size <bytes>] <file>\n"
              << "  download      --account <n> --folder <f> --remote-path <p> --output <o>\n"
              << "  list          --account <n> --folder <f> [--json]\n"
              << "  delete        --account <n> --folder <f> --remote-path <p>\n"
              << "  dedup check   --folder <f>\n"
              << "  dedup clean   --folder <f> [--dry-run]\n"
              << "  serve         [--addr <a>] [--port <p>] [--user <u>] [--pass <pw>]\n"
              << "                [--account <n>]\n";
}

static std::string get_arg(int argc, char** argv, const char* flag,
                            const char* default_val = "") {
    for (int i = 0; i < argc - 1; ++i) {
        if (std::strcmp(argv[i], flag) == 0) return argv[i + 1];
    }
    return default_val;
}

static bool has_flag(int argc, char** argv, const char* flag) {
    for (int i = 0; i < argc; ++i) {
        if (std::strcmp(argv[i], flag) == 0) return true;
    }
    return false;
}

static AccountConfig require_account(const AppConfig& cfg, const std::string& name) {
    std::optional<AccountConfig> ac;
    if (name.empty()) ac = default_account(cfg);
    else              ac = find_account(cfg, name);
    if (!ac) throw std::runtime_error(
        "Account '" + (name.empty() ? "(default)" : name) + "' not found. "
        "Run: mailfs account add --name <n> --host <h> --user <u>");
    return *ac;
}

// ── Commands ──────────────────────────────────────────────────────────────────

int cmd_account(int argc, char** argv) {
    if (argc < 2 || std::strcmp(argv[1], "add") != 0) {
        std::cerr << "Usage: mailfs account add --name <n> --host <h> [--port <p>] --user <u>\n";
        return 1;
    }
    std::string name = get_arg(argc, argv, "--name");
    std::string host = get_arg(argc, argv, "--host");
    std::string user = get_arg(argc, argv, "--user");
    int port = 993;
    std::string port_s = get_arg(argc, argv, "--port");
    if (!port_s.empty()) port = std::stoi(port_s);

    if (name.empty() || host.empty() || user.empty()) {
        std::cerr << "Error: --name, --host, and --user are required\n";
        return 1;
    }

    // Prompt for authorization code (no echo)
    std::string pass;
    std::cout << "Authorization code (授权码): ";
    std::cout.flush();
#ifdef _WIN32
    HANDLE h = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode; GetConsoleMode(h, &mode);
    SetConsoleMode(h, mode & ~ENABLE_ECHO_INPUT);
    std::getline(std::cin, pass);
    SetConsoleMode(h, mode);
#else
    struct termios oldt, newt;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~ECHO;
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);
    std::getline(std::cin, pass);
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif
    std::cout << "\n";

    AppConfig cfg = load_config();
    AccountConfig ac{name, host, port, user, pass};
    // Remove existing entry with same name
    cfg.accounts.erase(
        std::remove_if(cfg.accounts.begin(), cfg.accounts.end(),
                       [&](const AccountConfig& a) { return a.name == name; }),
        cfg.accounts.end());
    cfg.accounts.push_back(ac);
    save_config(cfg);
    std::cout << "Account '" << name << "' saved.\n";
    return 0;
}

int cmd_sync(int argc, char** argv) {
    AppConfig cfg = load_config();
    std::string acct_name = get_arg(argc, argv, "--account");
    std::string folder    = get_arg(argc, argv, "--folder");
    if (folder.empty()) { std::cerr << "Error: --folder required\n"; return 1; }

    try {
        auto ac = require_account(cfg, acct_name);
        auto r  = sync_folder(ac, folder, cfg.retry, cfg.db_path);
        std::cout << "Synced: " << r.new_blocks << " new blocks ("
                  << r.total_blocks << " total)\n";
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}

int cmd_upload(int argc, char** argv) {
    AppConfig cfg = load_config();
    std::string acct_name  = get_arg(argc, argv, "--account");
    std::string folder     = get_arg(argc, argv, "--folder");
    std::string chunk_s    = get_arg(argc, argv, "--chunk-size");
    // Last non-flag argument is the file path
    std::string file_path;
    for (int i = 1; i < argc; ++i) {
        if (argv[i][0] != '-' && (i == 0 || std::strcmp(argv[i-1], "--folder") != 0
                                  && std::strcmp(argv[i-1], "--account") != 0
                                  && std::strcmp(argv[i-1], "--chunk-size") != 0)) {
            file_path = argv[i];
        }
    }
    if (folder.empty() || file_path.empty()) {
        std::cerr << "Usage: mailfs upload --folder <f> [--account <n>] [--chunk-size <bytes>] <file>\n";
        return 1;
    }

    try {
        auto ac = require_account(cfg, acct_name);
        UploadOptions opts;
        opts.file_path   = file_path;
        opts.mail_folder = folder;
        opts.owner       = ac.user;
        if (!chunk_s.empty()) opts.chunk_size = static_cast<uint32_t>(std::stoul(chunk_s));

        upload_file(ac, opts, cfg.retry, cfg.db_path,
            [](const UploadProgress& p) {
                std::cout << "\r  Block " << p.block_index
                          << "/" << p.total_blocks << std::flush;
            });
        std::cout << "\nUpload complete.\n";
    } catch (const std::exception& e) {
        std::cerr << "\nError: " << e.what() << "\n";
        return 1;
    }
    return 0;
}

int cmd_download(int argc, char** argv) {
    AppConfig cfg = load_config();
    std::string acct_name   = get_arg(argc, argv, "--account");
    std::string folder      = get_arg(argc, argv, "--folder");
    std::string remote_path = get_arg(argc, argv, "--remote-path");
    std::string output      = get_arg(argc, argv, "--output");

    if (folder.empty() || remote_path.empty() || output.empty()) {
        std::cerr << "Usage: mailfs download --folder <f> --remote-path <p> --output <o>\n";
        return 1;
    }

    try {
        auto ac = require_account(cfg, acct_name);
        // In encrypted folders the DB key is the encrypted path
        std::string lookup_path = is_encrypted_folder(folder)
            ? xor_encrypt(remote_path) : remote_path;
        DownloadOptions opts{folder, lookup_path, output};
        download_file(ac, opts, cfg.retry, cfg.db_path,
            [](const DownloadProgress& p) {
                std::cout << "\r  Block " << p.block_index
                          << "/" << p.total_blocks << std::flush;
            });
        std::cout << "\nDownload complete: " << output << "\n";
    } catch (const std::exception& e) {
        std::cerr << "\nError: " << e.what() << "\n";
        return 1;
    }
    return 0;
}

int cmd_list(int argc, char** argv) {
    AppConfig cfg = load_config();
    std::string acct_name = get_arg(argc, argv, "--account");
    std::string folder    = get_arg(argc, argv, "--folder");
    bool json_output      = has_flag(argc, argv, "--json");

    if (folder.empty()) { std::cerr << "Error: --folder required\n"; return 1; }

    try {
        auto ac = require_account(cfg, acct_name);
        sync_folder(ac, folder, cfg.retry, cfg.db_path);

        auto db = open_db(cfg.db_path);
        BlockStore store(db);
        auto files = store.list_files(folder);
        bool enc = is_encrypted_folder(folder);

        if (json_output) {
            nlohmann::json arr = nlohmann::json::array();
            for (const auto& fi : files) {
                arr.push_back({
                    {"local_path",   enc ? xor_decrypt(fi.local_path) : fi.local_path},
                    {"filename",     enc ? xor_decrypt(fi.filename)   : fi.filename},
                    {"file_md5",     fi.file_md5},
                    {"file_size",    fi.file_size},
                    {"total_blocks", fi.total_blocks},
                    {"create_time",  fi.create_time},
                    {"owner",        fi.owner}
                });
            }
            std::cout << arr.dump(2) << "\n";
        } else {
            for (const auto& fi : files) {
                std::string path = enc ? xor_decrypt(fi.local_path) : fi.local_path;
                std::cout << path
                          << "  (" << fi.file_size << " bytes, "
                          << fi.total_blocks << " blocks)\n";
            }
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}

int cmd_delete(int argc, char** argv) {
    AppConfig cfg = load_config();
    std::string acct_name   = get_arg(argc, argv, "--account");
    std::string folder      = get_arg(argc, argv, "--folder");
    std::string remote_path = get_arg(argc, argv, "--remote-path");

    if (folder.empty() || remote_path.empty()) {
        std::cerr << "Usage: mailfs delete --folder <f> --remote-path <p>\n";
        return 1;
    }

    try {
        auto ac = require_account(cfg, acct_name);
        sync_folder(ac, folder, cfg.retry, cfg.db_path);

        auto db = open_db(cfg.db_path);
        BlockStore store(db);
        std::string lookup_path = is_encrypted_folder(folder)
            ? xor_encrypt(remote_path) : remote_path;
        auto blocks = store.get_blocks(folder, lookup_path);
        if (blocks.empty()) {
            std::cerr << "File not found: " << remote_path << "\n";
            return 1;
        }

        ImapConn conn = make_conn(ac);
        for (const auto& b : blocks) {
            imap_delete_uid(conn, folder, b.mail_uid, cfg.retry);
            store.delete_by_uid(folder, b.mail_uid);
        }
        std::cout << "Deleted " << blocks.size() << " blocks.\n";
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}

int cmd_dedup(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << "Usage: mailfs dedup <check|clean> --folder <f> [--dry-run]\n";
        return 1;
    }
    AppConfig cfg = load_config();
    std::string sub_cmd = argv[1];
    std::string folder  = get_arg(argc, argv, "--folder");
    if (folder.empty()) { std::cerr << "Error: --folder required\n"; return 1; }

    try {
        if (sub_cmd == "check") {
            auto r = dedup_check(folder, cfg.db_path);
            std::cout << "Duplicate groups: " << r.duplicate_groups
                      << ", redundant blocks: " << r.duplicate_blocks << "\n";
        } else if (sub_cmd == "clean") {
            std::string acct_name = get_arg(argc, argv, "--account");
            bool dry_run          = has_flag(argc, argv, "--dry-run");
            auto ac = require_account(cfg, acct_name);
            auto r  = dedup_clean(ac, folder, cfg.retry, cfg.db_path, dry_run);
            if (dry_run) {
                std::cout << "[dry-run] Would remove " << r.duplicate_blocks
                          << " redundant blocks in " << r.duplicate_groups << " groups.\n";
            } else {
                std::cout << "Removed " << r.duplicate_blocks
                          << " redundant blocks in " << r.duplicate_groups << " groups.\n";
            }
        } else {
            std::cerr << "Unknown dedup subcommand: " << sub_cmd << "\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}

int cmd_serve(int argc, char** argv) {
    AppConfig cfg = load_config();
    HttpServerOptions opts;
    opts.addr       = get_arg(argc, argv, "--addr", "0.0.0.0");
    std::string port_s = get_arg(argc, argv, "--port", "8080");
    opts.port       = std::stoi(port_s);
    opts.basic_user = get_arg(argc, argv, "--user");
    opts.basic_pass = get_arg(argc, argv, "--pass");
    opts.db_path    = cfg.db_path;
    opts.retry      = cfg.retry;

    std::string acct_name = get_arg(argc, argv, "--account");
    try {
        opts.account = require_account(cfg, acct_name);
    } catch (const std::exception& e) {
        std::cerr << "Warning: " << e.what() << " (download endpoint disabled)\n";
    }

    run_http_server(opts);
    return 0;
}

// ── Entry point ───────────────────────────────────────────────────────────────

#ifdef _WIN32
// On Windows, argv is in the ANSI code page. Re-read from the Unicode command
// line and convert to UTF-8 so folder names with non-ASCII chars work correctly.
static std::vector<std::string> g_utf8_args;
static std::vector<char*>       g_utf8_argv;

static void init_utf8_argv(int& argc, char**& argv) {
    int wargc = 0;
    wchar_t** wargv = CommandLineToArgvW(GetCommandLineW(), &wargc);
    if (!wargv) return;
    g_utf8_args.resize(wargc);
    g_utf8_argv.resize(wargc + 1, nullptr);
    for (int i = 0; i < wargc; ++i) {
        int n = WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, nullptr, 0, nullptr, nullptr);
        if (n <= 0) { g_utf8_args[i] = ""; }
        else {
            g_utf8_args[i].resize(static_cast<size_t>(n)); // n includes null terminator
            WideCharToMultiByte(CP_UTF8, 0, wargv[i], -1, &g_utf8_args[i][0], n, nullptr, nullptr);
            g_utf8_args[i].resize(static_cast<size_t>(n - 1)); // strip null
        }
        g_utf8_argv[i] = &g_utf8_args[i][0];
    }
    LocalFree(wargv);
    argc = wargc;
    argv = g_utf8_argv.data();
}
#endif

int main(int argc, char** argv) {
#ifdef _WIN32
    init_utf8_argv(argc, argv);
#endif
    if (argc < 2) { print_usage(argv[0]); return 1; }

    const char* cmd = argv[1];
    if (std::strcmp(cmd, "--help") == 0 || std::strcmp(cmd, "-h") == 0) {
        print_usage(argv[0]); return 0;
    }
    if (std::strcmp(cmd, "--version") == 0 || std::strcmp(cmd, "-v") == 0) {
        std::cout << "mailfs 1.0.0\n"; return 0;
    }
    if (std::strcmp(cmd, "account") == 0)  return cmd_account(argc - 1, argv + 1);
    if (std::strcmp(cmd, "sync") == 0)     return cmd_sync(argc - 1, argv + 1);
    if (std::strcmp(cmd, "upload") == 0)   return cmd_upload(argc - 1, argv + 1);
    if (std::strcmp(cmd, "download") == 0) return cmd_download(argc - 1, argv + 1);
    if (std::strcmp(cmd, "list") == 0)     return cmd_list(argc - 1, argv + 1);
    if (std::strcmp(cmd, "delete") == 0)   return cmd_delete(argc - 1, argv + 1);
    if (std::strcmp(cmd, "dedup") == 0)    return cmd_dedup(argc - 1, argv + 1);
    if (std::strcmp(cmd, "serve") == 0)    return cmd_serve(argc - 1, argv + 1);

    std::cerr << "Unknown command: " << cmd << "\n";
    print_usage(argv[0]);
    return 1;
}
