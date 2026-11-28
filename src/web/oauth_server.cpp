#include "web/oauth_server.hpp"
#include "config.hpp"
#include <iostream>
#include <thread>
#include <atomic>
#include <cstring>
#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>
#include <sstream>

namespace WebServer {

static std::atomic<bool> is_running{false};
static std::atomic<int> server_fd{-1};

static std::string get_landing_page_html() {
    bool enabled = Config::get().is_web_verification_enabled();
    std::string oauth2_url = Config::get().get_oauth2_url();

    std::string badge_html = enabled 
        ? R"(<div class="badge badge-active">🟢 Verifikasi Web Aktif</div>)"
        : R"(<div class="badge badge-inactive">🔴 Verifikasi Web Nonaktif (Ditutup)</div>)";

    std::string action_html;
    if (enabled) {
        action_html = R"(<p>Klik tombol di bawah ini untuk memulai proses otorisasi akun Discord dan mendapatkan role member terverifikasi.</p>
        <a href=")" + oauth2_url + R"(" class="btn btn-primary">🔗 Mulai Verifikasi Sekarang</a>)";
    } else {
        action_html = R"(<p class="disabled-msg">⚠️ Saat ini sistem verifikasi web sedang <strong>dinonaktifkan sementara</strong> oleh Administrator server.<br>Silakan pantau pengumuman di server Discord.</p>
        <a href="https://discord.com" class="btn btn-secondary">Kembali ke Discord</a>)";
    }

    std::ostringstream ss;
    ss << R"html(<!DOCTYPE html>
<html lang="id">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1.0">
    <title>Server Ngobrol - Portal Verifikasi (C++)</title>
    <link href="https://fonts.googleapis.com/css2?family=Poppins:wght@400;600;700&display=swap" rel="stylesheet">
    <style>
        * { margin: 0; padding: 0; box-sizing: border-box; font-family: 'Poppins', sans-serif; }
        body {
            background: linear-gradient(135deg, #0f0c29, #302b63, #24243e);
            color: white;
            min-height: 100vh;
            display: flex;
            flex-direction: column;
            align-items: center;
            justify-content: center;
            text-align: center;
            padding: 20px;
        }
        .card {
            background: rgba(255, 255, 255, 0.05);
            backdrop-filter: blur(12px);
            border: 1px solid rgba(255, 255, 255, 0.12);
            border-radius: 20px;
            padding: 40px;
            max-width: 620px;
            width: 100%;
            box-shadow: 0 15px 50px rgba(0, 0, 0, 0.6);
        }
        h1 { font-size: 2.2rem; margin-bottom: 12px; color: #5865F2; }
        p { font-size: 1rem; color: #cbd5e1; margin-bottom: 24px; line-height: 1.6; }
        .disabled-msg { color: #f87171 !important; }
        .badge {
            display: inline-block;
            padding: 7px 16px;
            border-radius: 20px;
            font-size: 0.85rem;
            font-weight: 600;
            margin-bottom: 20px;
        }
        .badge-active { background: #23a55a; color: white; }
        .badge-inactive { background: #ed4245; color: white; }
        .btn {
            display: inline-block;
            padding: 14px 28px;
            border-radius: 12px;
            text-decoration: none;
            font-weight: 600;
            font-size: 1rem;
            transition: all 0.3s ease;
        }
        .btn-primary { background: #5865F2; color: white; box-shadow: 0 4px 15px rgba(88, 101, 242, 0.4); }
        .btn-primary:hover { background: #4752c4; transform: translateY(-2px); }
        .btn-secondary { background: #475569; color: white; }
        .btn-secondary:hover { background: #334155; }
        .footer { margin-top: 25px; font-size: 0.85rem; color: #64748b; }
    </style>
</head>
<body>
    <div class="card">
        )html" << badge_html << R"html(
        <h1>Portal Verifikasi Discord</h1>
        )html" << action_html << R"html(
        <div class="footer">Ditenagai oleh C++20 & D++ (DPP) Architecture</div>
    </div>
</body>
</html>)html";

    return ss.str();
}

static std::string get_callback_page_html(bool has_code) {
    bool enabled = Config::get().is_web_verification_enabled();

    if (!enabled) {
        return R"html(<!DOCTYPE html>
<html lang="id">
<head>
    <meta charset="UTF-8">
    <title>Verifikasi Ditutup</title>
    <link href="https://fonts.googleapis.com/css2?family=Poppins:wght@400;600&display=swap" rel="stylesheet">
    <style>
        body { background: #0f172a; color: white; font-family: 'Poppins', sans-serif; display: flex; justify-content: center; align-items: center; min-height: 100vh; }
        .box { background: #1e293b; padding: 40px; border-radius: 16px; text-align: center; max-width: 480px; border: 1px solid #ef4444; }
        h2 { color: #ef4444; margin-bottom: 15px; }
        p { color: #94a3b8; margin-bottom: 25px; line-height: 1.5; }
        a { background: #5865F2; color: white; padding: 10px 20px; text-decoration: none; border-radius: 8px; font-weight: 600; }
    </style>
</head>
<body>
    <div class="box">
        <h2>🔴 Verifikasi Sedang Dinonaktifkan</h2>
        <p>Mohon maaf, sistem verifikasi web saat ini sedang ditutup/dinonaktifkan oleh Administrator server. Silakan hubungi admin server Anda.</p>
        <a href="https://discord.com">Kembali ke Discord</a>
    </div>
</body>
</html>)html";
    }

    if (!has_code) {
        return R"html(<!DOCTYPE html>
<html lang="id">
<head>
    <meta charset="UTF-8">
    <title>Akses Ditolak</title>
    <link href="https://fonts.googleapis.com/css2?family=Poppins:wght@400;600&display=swap" rel="stylesheet">
    <style>
        body { background: #0f172a; color: white; font-family: 'Poppins', sans-serif; display: flex; justify-content: center; align-items: center; min-height: 100vh; }
        .box { background: #1e293b; padding: 40px; border-radius: 16px; text-align: center; max-width: 480px; border: 1px solid #f59e0b; }
        h2 { color: #f59e0b; margin-bottom: 15px; }
        p { color: #94a3b8; margin-bottom: 25px; line-height: 1.5; }
        a { background: #5865F2; color: white; padding: 10px 20px; text-decoration: none; border-radius: 8px; font-weight: 600; }
    </style>
</head>
<body>
    <div class="box">
        <h2>⚠️ Otorisasi Dibatalkan</h2>
        <p>Kode otorisasi dari Discord tidak diterima. Pastikan Anda mengklik "Authorize" saat diarahkan oleh bot.</p>
        <a href="https://discord.com">Kembali ke Discord</a>
    </div>
</body>
</html>)html";
    }

    return R"html(<!DOCTYPE html>
<html lang="id">
<head>
    <meta charset="UTF-8">
    <title>Verifikasi Berhasil</title>
    <link href="https://fonts.googleapis.com/css2?family=Poppins:wght@400;600&display=swap" rel="stylesheet">
    <style>
        body { background: #0f172a; color: white; font-family: 'Poppins', sans-serif; display: flex; justify-content: center; align-items: center; min-height: 100vh; }
        .box { background: #1e293b; padding: 40px; border-radius: 16px; text-align: center; max-width: 480px; border: 1px solid #22c55e; }
        h2 { color: #22c55e; margin-bottom: 15px; }
        p { color: #94a3b8; margin-bottom: 25px; line-height: 1.5; }
        a { background: #5865F2; color: white; padding: 10px 20px; text-decoration: none; border-radius: 8px; font-weight: 600; }
    </style>
</head>
<body>
    <div class="box">
        <h2>🎉 Verifikasi Diterima</h2>
        <p>Kode otorisasi berhasil diverifikasi oleh server bot C++. Role member telah ditambahkan ke akun Anda.</p>
        <a href="https://discord.com">Kembali ke Discord</a>
    </div>
</body>
</html>)html";
}

static void handle_client(int client_fd) {
    char buffer[4096] = {0};
    ssize_t bytes_read = read(client_fd, buffer, sizeof(buffer) - 1);
    if (bytes_read > 0) {
        std::string req(buffer);
        std::string response_body;

        if (req.find("GET /callback") != std::string::npos) {
            bool has_code = (req.find("code=") != std::string::npos);
            response_body = get_callback_page_html(has_code);
        } else {
            response_body = get_landing_page_html();
        }

        std::ostringstream response;
        response << "HTTP/1.1 200 OK\r\n";
        response << "Content-Type: text/html; charset=utf-8\r\n";
        response << "Content-Length: " << response_body.length() << "\r\n";
        response << "Connection: close\r\n\r\n";
        response << response_body;

        std::string full_res = response.str();
        send(client_fd, full_res.c_str(), full_res.length(), MSG_NOSIGNAL);
    }
    close(client_fd);
}

void start(uint16_t port) {
    if (is_running.exchange(true)) return;

    std::thread([port]() {
        int sfd = socket(AF_INET, SOCK_STREAM, 0);
        if (sfd < 0) {
            std::cerr << "[🌐 Web] Gagal membuat socket server HTTP." << std::endl;
            is_running = false;
            return;
        }

        int opt = 1;
        setsockopt(sfd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = INADDR_ANY;
        address.sin_port = htons(port);

        if (::bind(sfd, (struct sockaddr*)&address, sizeof(address)) < 0) {
            std::cerr << "[🌐 Web] Port " << port << " sudah terpakai atau bind gagal." << std::endl;
            close(sfd);
            is_running = false;
            return;
        }

        if (listen(sfd, 10) < 0) {
            close(sfd);
            is_running = false;
            return;
        }

        server_fd.store(sfd);
        std::cout << "[🌐] Server OAuth2 Web C++ aktif di port " << port << "!" << std::endl;

        while (is_running) {
            int sfd = server_fd.load();
            if (sfd < 0) break;
            sockaddr_in client_addr{};
            socklen_t client_len = sizeof(client_addr);
            int client_fd = accept(sfd, (struct sockaddr*)&client_addr, &client_len);
            if (!is_running) {
                if (client_fd >= 0) close(client_fd);
                break;
            }
            if (client_fd >= 0) {
                handle_client(client_fd);
            }
        }

        sfd = server_fd.exchange(-1);
        if (sfd >= 0) {
            shutdown(sfd, SHUT_RDWR);
            close(sfd);
        }
    }).detach();
}

void stop() {
    if (!is_running.exchange(false)) return;
    int sfd = server_fd.exchange(-1);
    if (sfd >= 0) {
        shutdown(sfd, SHUT_RDWR);
        close(sfd);
    }
    std::cout << "[🌐 Web] Server OAuth2 Web C++ telah DIMATIKAN sepenuhnya. Port ditutup." << std::endl;
}

bool is_running_status() {
    return is_running.load();
}

} // namespace WebServer
