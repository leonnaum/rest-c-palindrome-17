// ============================================================================
// REST-сервер: точка входа.
// ============================================================================

#include "src/lib/httplib.h"
#include "src/json.hpp"
#include "src/crypto.hpp"
#include "src/database.hpp"
#include "src/routes/auth.hpp"
#include "src/routes/public.hpp"
#include "src/modules/example/stats.hpp"
#include "src/modules/individual/task.hpp"


#include <iostream>
#include <exception>

int main(int argc, char* argv[]) {
    bool lan = argc == 2 && std::string(argv[1]) == "--lan";
    if (argc != 1 && !lan) {
        std::cerr << "Usage: rest_server.exe [--lan]\n";
        return 2;
    }
    const char* host = lan ? "0.0.0.0" : "127.0.0.1";
    // ---- 1. Инициализация ----
    if (!load_sqlite_dll()) { std::cerr << "[FATAL] SQLite loader failed\n"; return 1; }
    if (!init_database())   { std::cerr << "[FATAL] Database init failed\n"; return 1; }



    // ---- 2. Создаём сервер ----
    httplib::Server svr;
    // A second instance must not share this listener or revoke its sessions.
    svr.set_socket_options([](socket_t sock) {
#ifdef _WIN32
        httplib::set_socket_opt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, 1);
#else
        httplib::set_socket_opt(sock, SOL_SOCKET, SO_REUSEADDR, 1);
#endif
    });

    // ---- 3. Ограничение размера тела запроса ----
    svr.set_payload_max_length(1024 * 1024);

    // ---- 4. Логирование запросов ----
    svr.set_logger([](const httplib::Request& req, const httplib::Response& res) {
        std::cout << "[" << req.method << "] " << req.path
                  << " -> " << res.status << std::endl;
    });

    // ---- 5. Единый формат ошибок ----
    svr.set_error_handler([](const httplib::Request& req, httplib::Response& res) {
        if (!res.body.empty()) return;
        JObj o;
        o.int_("status", res.status);
        o.str("error", "Request failed");
        o.str("path", req.path);
        res.set_content(o.str(), "application/json");
    });

    // ---- 6. Перехват исключений ----
    svr.set_exception_handler(
        [](const httplib::Request&, httplib::Response& res, std::exception_ptr ep) {
            std::string msg = "unknown";
            try { std::rethrow_exception(ep); }
            catch (const std::exception& e) { msg = e.what(); }
            catch (...) {}
            JObj o;
            o.str("error", "Internal error");
            o.str("detail", msg);
            res.status = 500;
            res.set_content(o.str(), "application/json");
        });

    // ---- 7. CORS ----
    svr.set_pre_routing_handler([](const httplib::Request&, httplib::Response& res) {
        res.set_header("Access-Control-Allow-Origin", "*");
        res.set_header("Access-Control-Allow-Methods", "GET,POST,PUT,DELETE,OPTIONS");
        res.set_header("Access-Control-Allow-Headers", "Authorization,Content-Type");
        return httplib::Server::HandlerResponse::Unhandled;
    });

   svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) {
        res.status = 204;
    });    

    // ---- 8. Healthcheck ----
    svr.Get("/health", [](const httplib::Request&, httplib::Response& res) {
        JObj o;
        o.str("status", "ok");
        res.set_content(o.str(), "application/json");
    });

    // ---- 9. Роуты ----
    Auth::init_routes(svr);
    Public::init_routes(svr);
    Example::init_routes(svr);      
    Individual::init_routes(svr);    

    // ---- 10. Веб-интерфейс и запуск ----
    if (!svr.set_mount_point("/", "frontend"))
        std::cerr << "Frontend directory not found; API remains available\n";
    if (!svr.bind_to_port(host, 18017)) {
        std::cerr << "Cannot bind to " << host << ":18017\n";
        sqlite3_close(db);
        return 1;
    }
    sqlite3_exec(db, "DELETE FROM sessions;", nullptr, nullptr, nullptr);
    std::cout << "=============================================\n"
              << "  Server listening on " << host << ":18017\n"
              << "  Demo: http://127.0.0.1:18017/palindrome.html\n"
              << "  Health: http://127.0.0.1:18017/health\n";
    if (lan) std::cout << "  LAN mode: use this PC's IPv4 address on the phone\n";
    std::cout << "=============================================" << std::endl;
    bool ok = svr.listen_after_bind();
    sqlite3_close(db);
    return ok ? 0 : 1;
}
