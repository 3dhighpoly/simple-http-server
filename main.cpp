#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <mutex>
#include <ctime>

#include <unistd.h>        // geteuid()
#include "libs/httplib.h"  // cpp-httplib

#include <fstream>
#include <cctype>

using namespace std;

static vector<string> g_logs;
static mutex g_logs_mtx;

static string now_time() {
    time_t t = time(nullptr);
    tm tmv{};
    localtime_r(&t, &tmv);

    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmv);
    return string(buf);
}

static void add_log(const string& line) {
    lock_guard<mutex> lock(g_logs_mtx);
    g_logs.push_back(now_time() + " " + line);
    if (g_logs.size() > 1000) g_logs.erase(g_logs.begin(), g_logs.begin() + 200);
}

static string dump_logs() {
    lock_guard<mutex> lock(g_logs_mtx);
    ostringstream oss;
    for (const auto& l : g_logs) oss << l << "\n";
    return oss.str();
}

// Функция для безопасного получения имени файла из загруженного файла
static std::string sanitize_filename(const std::string& name) {
    std::string base = name;
    auto pos = base.find_last_of("/\\");
    if (pos != std::string::npos) base = base.substr(pos + 1);

    std::string out;
    out.reserve(base.size());
    for (unsigned char ch : base) {
        if (std::isalnum(ch) || ch == '.' || ch == '_' || ch == '-') out.push_back((char)ch);
        else out.push_back('_');
    }

    if (out.empty()) out = "upload.bin";
    return out;
}

int main() {
    if (geteuid() != 0) {
        cerr << "Error: program must be run as root\n";
        return 1;
    }

    httplib::Server svr;

    svr.set_pre_routing_handler([](const httplib::Request& req, httplib::Response& /*res*/) {
        add_log(req.method + " " + req.path);
        return httplib::Server::HandlerResponse::Unhandled;
    });

    // /info
    svr.Get("/info", [](const httplib::Request& /*req*/, httplib::Response& res) {
        res.set_content("OK\n", "text/plain; charset=utf-8");
    });

    // /log
    svr.Get("/log", [](const httplib::Request& /*req*/, httplib::Response& res) {
        res.set_content(dump_logs(), "text/plain; charset=utf-8");
    });

    svr.Post("/upload", [](const httplib::Request& req, httplib::Response& res) {
    // Проверяем multipart
    if (!req.is_multipart_form_data()) {
        res.status = 400;
        res.set_content("Expected multipart/form-data\n", "text/plain; charset=utf-8");
        return;
    }

    // Проверяем, что есть файл с ключом "file"
    if (!req.form.has_file("file")) {
        res.status = 400;
        res.set_content("Missing form field 'file'\n", "text/plain; charset=utf-8");
        return;
    }

    // Достаём файл
    const auto file = req.form.get_file("file");

    std::string safe_name = sanitize_filename(file.filename);

    std::string out_path = "/tmp/" + now_time();
    for (char& c : out_path) if (c == ' ' || c == ':') c = '_';
    out_path += "_" + safe_name;

    std::ofstream ofs(out_path, std::ios::binary);
    if (!ofs) {
        res.status = 500;
        res.set_content("Failed to open /tmp for writing\n", "text/plain; charset=utf-8");
        add_log("UPLOAD failed: cannot open " + out_path);
        return;
    }
    ofs.write(file.content.data(), (std::streamsize)file.content.size());
    ofs.close();

    add_log("UPLOAD ok: saved " + out_path + " (" + std::to_string(file.content.size()) + " bytes)");
    res.status = 200;
    res.set_content("Saved to: " + out_path + "\n", "text/plain; charset=utf-8");
    });

    add_log("Server starting on port 1616");
    cout << "Listening on 0.0.0.0:1616\n";

    if (!svr.listen("0.0.0.0", 1616)) {
        cerr << "Failed to start server on port 1616\n";
        return 2;
    }

    return 0;
}
