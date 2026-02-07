# Simple HTTP server written in C++ using cpp-httplib.

Features:
- Checks if the program is started as root
- Runs an HTTP server on port 1616
- In-memory request logging
- File upload support (multipart/form-data)

Build:
Linux, g++ with C++17 support

g++ -std=c++17 main.cpp -o server -pthread

Run:
sudo ./server

Endpoints:
GET  /info   - server status
GET  /log    - in-memory log
POST /upload - upload file to /tmp

Upload example:
curl -F "file=@test.txt" http://127.0.0.1:1616/upload
