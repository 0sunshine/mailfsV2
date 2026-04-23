#include "builder.h"
#include "../crypto/crypto.h"
#include <sstream>
#include <iomanip>
#include <cstring>

static std::string random_boundary() {
    static unsigned counter = 0;
    std::ostringstream ss;
    ss << "----=_MailfsBoundary_" << std::setfill('0') << std::setw(8) << std::hex << (++counter);
    return ss.str();
}

std::vector<uint8_t> build_mime_message(const MimeParams& p) {
    std::string boundary = random_boundary();
    std::ostringstream msg;

    // Headers
    msg << "From: " << p.from_addr << "\r\n";
    msg << "To: "   << p.to_addr   << "\r\n";
    msg << "Subject: " << p.subject << "\r\n";
    msg << "MIME-Version: 1.0\r\n";
    msg << "Content-Type: multipart/mixed; boundary=\"" << boundary << "\"\r\n";
    msg << "\r\n";

    // Part 1: metadata (text/plain)
    msg << "--" << boundary << "\r\n";
    msg << "Content-Type: text/plain; charset=utf-8\r\n";
    msg << "Content-Transfer-Encoding: 7bit\r\n";
    msg << "\r\n";
    msg << p.metadata_body << "\r\n";

    // Part 2: block data (application/octet-stream, base64)
    std::string wrapped = base64_encode_wrapped(p.block_data.data(), p.block_data.size());

    msg << "--" << boundary << "\r\n";
    msg << "Content-Type: application/octet-stream\r\n";
    msg << "Content-Transfer-Encoding: base64\r\n";
    msg << "Content-Disposition: attachment; filename=\"" << p.filename << "\"\r\n";
    msg << "\r\n";
    msg << wrapped;

    msg << "--" << boundary << "--\r\n";

    std::string s = msg.str();
    return std::vector<uint8_t>(s.begin(), s.end());
}
