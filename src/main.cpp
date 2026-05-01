#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <fstream>
#include <cctype>
#include <stdexcept>
#include <cstdint>
#include <filesystem>
#include <sstream>
#include <iomanip>
#include <algorithm>

#define NOMINMAX
#include <winsock2.h>
#include <ws2tcpip.h>

#pragma comment(lib, "Ws2_32.lib")

#include "lib/nlohmann/json.hpp"

using json = nlohmann::json;

struct BencodeValue {
    enum Type {
        STRING,
        INTEGER,
        LIST,
        DICTIONARY
    } type;

    std::string str_value;
    int64_t int_value = 0;
    std::vector<BencodeValue> list_value;
    std::map<std::string, BencodeValue> dict_value;
};

struct MetaInfo {
    std::string file_name;
    size_t file_length = 0;
    size_t piece_length = 0;
    std::vector<std::string> piece_hashes;
    std::string ip;
    int port = 0;
};

BencodeValue parse_bencoded_value(const std::string& s, size_t& pos);

BencodeValue parse_bencoded_string(const std::string& s, size_t& pos) {
    if (pos >= s.size() || !std::isdigit(static_cast<unsigned char>(s[pos]))) {
        throw std::runtime_error("Expected string at position " + std::to_string(pos));
    }

    size_t colon_index = pos;
    while (colon_index < s.size() && std::isdigit(static_cast<unsigned char>(s[colon_index]))) {
        colon_index++;
    }

    if (colon_index >= s.size() || s[colon_index] != ':') {
        throw std::runtime_error("Missing ':' in string");
    }

    std::string length_str = s.substr(pos, colon_index - pos);
    size_t length = std::stoull(length_str);

    pos = colon_index + 1;

    if (pos + length > s.size()) {
        throw std::runtime_error("String goes past end of input");
    }

    BencodeValue result;
    result.type = BencodeValue::STRING;
    result.str_value = s.substr(pos, length);

    pos += length;
    return result;
}

BencodeValue parse_bencoded_integer(const std::string& s, size_t& pos) {
    if (pos >= s.size() || s[pos] != 'i') {
        throw std::runtime_error("Expected integer at position " + std::to_string(pos));
    }

    pos++;

    size_t end_index = s.find('e', pos);
    if (end_index == std::string::npos) {
        throw std::runtime_error("Missing 'e' at end of integer");
    }

    std::string number_str = s.substr(pos, end_index - pos);

    if (number_str.empty()) {
        throw std::runtime_error("Empty integer");
    }

    if (number_str == "-0") {
        throw std::runtime_error("Negative zero is invalid");
    }

    if (number_str[0] == '0' && number_str.size() > 1) {
        throw std::runtime_error("Leading zero is invalid");
    }

    if (number_str[0] == '-' && number_str.size() > 2 && number_str[1] == '0') {
        throw std::runtime_error("Leading zero in negative integer is invalid");
    }

    size_t start = (number_str[0] == '-') ? 1 : 0;
    for (size_t i = start; i < number_str.size(); i++) {
        if (!std::isdigit(static_cast<unsigned char>(number_str[i]))) {
            throw std::runtime_error("Invalid character in integer");
        }
    }

    BencodeValue result;
    result.type = BencodeValue::INTEGER;
    result.int_value = std::stoll(number_str);

    pos = end_index + 1;
    return result;
}

BencodeValue parse_bencoded_list(const std::string& s, size_t& pos) {
    if (pos >= s.size() || s[pos] != 'l') {
        throw std::runtime_error("Expected list at position " + std::to_string(pos));
    }

    pos++;

    BencodeValue result;
    result.type = BencodeValue::LIST;

    while (pos < s.size() && s[pos] != 'e') {
        result.list_value.push_back(parse_bencoded_value(s, pos));
    }

    if (pos >= s.size() || s[pos] != 'e') {
        throw std::runtime_error("Missing 'e' at end of list");
    }

    pos++;
    return result;
}

BencodeValue parse_bencoded_dictionary(const std::string& s, size_t& pos) {
    if (pos >= s.size() || s[pos] != 'd') {
        throw std::runtime_error("Expected dictionary at position " + std::to_string(pos));
    }

    pos++;

    BencodeValue result;
    result.type = BencodeValue::DICTIONARY;

    while (pos < s.size() && s[pos] != 'e') {
        BencodeValue key = parse_bencoded_string(s, pos);
        BencodeValue value = parse_bencoded_value(s, pos);
        result.dict_value[key.str_value] = value;
    }

    if (pos >= s.size() || s[pos] != 'e') {
        throw std::runtime_error("Missing 'e' at end of dictionary");
    }

    pos++;
    return result;
}

BencodeValue parse_bencoded_value(const std::string& s, size_t& pos) {
    if (pos >= s.size()) {
        throw std::runtime_error("Unexpected end of input");
    }

    char current = s[pos];

    if (std::isdigit(static_cast<unsigned char>(current))) {
        return parse_bencoded_string(s, pos);
    } else if (current == 'i') {
        return parse_bencoded_integer(s, pos);
    } else if (current == 'l') {
        return parse_bencoded_list(s, pos);
    } else if (current == 'd') {
        return parse_bencoded_dictionary(s, pos);
    } else {
        throw std::runtime_error("Unknown bencoded value at position " + std::to_string(pos));
    }
}

json to_json(const BencodeValue& value) {
    if (value.type == BencodeValue::STRING) {
        return value.str_value;
    } else if (value.type == BencodeValue::INTEGER) {
        return value.int_value;
    } else if (value.type == BencodeValue::LIST) {
        json arr = json::array();
        for (const auto& item : value.list_value) {
            arr.push_back(to_json(item));
        }
        return arr;
    } else {
        json obj = json::object();
        for (const auto& pair : value.dict_value) {
            obj[pair.first] = to_json(pair.second);
        }
        return obj;
    }
}

BencodeValue decode_bencoded(const std::string& encoded_value) {
    size_t pos = 0;
    BencodeValue result = parse_bencoded_value(encoded_value, pos);

    if (pos != encoded_value.size()) {
        throw std::runtime_error("Extra data after valid bencoded value");
    }

    return result;
}

std::string read_file_bytes(const std::string& filename) {
    std::ifstream file(filename, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Could not open file: " + filename);
    }

    return std::string(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );
}

void print_torrent_info(const std::string& filename) {
    std::string file_data = read_file_bytes(filename);

    size_t pos = 0;
    BencodeValue root = parse_bencoded_value(file_data, pos);

    if (root.type != BencodeValue::DICTIONARY) {
        throw std::runtime_error("Torrent file root must be a dictionary");
    }

    if (!root.dict_value.count("announce")) {
        throw std::runtime_error("Missing 'announce' field");
    }

    if (!root.dict_value.count("info")) {
        throw std::runtime_error("Missing 'info' field");
    }

    BencodeValue announce = root.dict_value["announce"];
    BencodeValue info = root.dict_value["info"];

    if (announce.type != BencodeValue::STRING) {
        throw std::runtime_error("'announce' must be a string");
    }

    if (info.type != BencodeValue::DICTIONARY) {
        throw std::runtime_error("'info' must be a dictionary");
    }

    if (!info.dict_value.count("length")) {
        throw std::runtime_error("Only single-file torrents are supported right now");
    }

    BencodeValue length = info.dict_value["length"];

    if (length.type != BencodeValue::INTEGER) {
        throw std::runtime_error("'length' must be an integer");
    }

    std::cout << "Tracker URL: " << announce.str_value << "\n";
    std::cout << "Length: " << length.int_value << "\n";
}

std::string simple_hash(const std::string& piece) {
    uint64_t hash = 14695981039346656037ULL;
    for (unsigned char c : piece) {
        hash ^= c;
        hash *= 1099511628211ULL;
    }

    std::ostringstream out;
    out << std::hex << std::setw(16) << std::setfill('0') << hash;
    return out.str();
}

void write_meta_file(const MetaInfo& meta, const std::string& newFile) {
    std::ofstream outFile(newFile);
    if (!outFile) {
        throw std::runtime_error("Could not create metadata file: " + newFile);
    }

    outFile << "file_name=" << meta.file_name << "\n";
    outFile << "file_length=" << meta.file_length << "\n";
    outFile << "piece_length=" << meta.piece_length << "\n";
    outFile << "ip=" << meta.ip << "\n";
    outFile << "port=" << meta.port << "\n";
    outFile << "piece_count=" << meta.piece_hashes.size() << "\n";

    for (size_t i = 0; i < meta.piece_hashes.size(); i++) {
        outFile << "piece_hash_" << i << "=" << meta.piece_hashes[i] << "\n";
    }
}

MetaInfo load_meta(const std::string& metaPath) {
    std::ifstream inFile(metaPath);
    if (!inFile) {
        throw std::runtime_error("Could not open metadata file: " + metaPath);
    }

    MetaInfo meta;
    std::string line;
    size_t declared_piece_count = 0;

    while (std::getline(inFile, line)) {
        if (line.empty()) {
            continue;
        }

        size_t eq = line.find('=');
        if (eq == std::string::npos) {
            throw std::runtime_error("Invalid metadata line: " + line);
        }

        std::string key = line.substr(0, eq);
        std::string value = line.substr(eq + 1);

        if (key == "file_name") {
            meta.file_name = value;
        } else if (key == "file_length") {
            meta.file_length = std::stoull(value);
        } else if (key == "piece_length") {
            meta.piece_length = std::stoull(value);
        } else if (key == "ip") {
            meta.ip = value;
        } else if (key == "port") {
            meta.port = std::stoi(value);
        } else if (key == "piece_count") {
            declared_piece_count = std::stoull(value);
            meta.piece_hashes.resize(declared_piece_count);
        } else if (key.rfind("piece_hash_", 0) == 0) {
            size_t index = std::stoull(key.substr(11));

            if (index >= meta.piece_hashes.size()) {
                meta.piece_hashes.resize(index + 1);
            }

            meta.piece_hashes[index] = value;
        }
    }

    if (meta.file_name.empty()) {
        throw std::runtime_error("Missing file_name in metadata");
    }
    if (meta.file_length == 0) {
        throw std::runtime_error("Missing or invalid file_length in metadata");
    }
    if (meta.piece_length == 0) {
        throw std::runtime_error("Missing or invalid piece_length in metadata");
    }
    if (meta.ip.empty()) {
        throw std::runtime_error("Missing ip in metadata");
    }
    if (meta.port <= 0) {
        throw std::runtime_error("Missing or invalid port in metadata");
    }
    if (declared_piece_count == 0) {
        throw std::runtime_error("Missing or invalid piece_count in metadata");
    }
    if (meta.piece_hashes.size() != declared_piece_count) {
        throw std::runtime_error("Piece count does not match metadata");
    }

    for (size_t i = 0; i < meta.piece_hashes.size(); i++) {
        if (meta.piece_hashes[i].empty()) {
            throw std::runtime_error("Missing piece hash at index " + std::to_string(i));
        }
    }

    return meta;
}

void print_meta_info(const MetaInfo& meta) {
    std::cout << "File name: " << meta.file_name << "\n";
    std::cout << "File length: " << meta.file_length << "\n";
    std::cout << "Piece length: " << meta.piece_length << "\n";
    std::cout << "Seeder IP: " << meta.ip << "\n";
    std::cout << "Seeder Port: " << meta.port << "\n";
    std::cout << "Piece count: " << meta.piece_hashes.size() << "\n";

    for (size_t i = 0; i < meta.piece_hashes.size(); i++) {
        std::cout << "Piece " << i << " hash: " << meta.piece_hashes[i] << "\n";
    }
}

MetaInfo make_meta(const std::string& path, const std::string& newFile, const std::string& ip, int port) {
    const size_t PIECE_LENGTH = 1024;

    if (!std::filesystem::exists(path)) {
        throw std::runtime_error("Input file does not exist: " + path);
    }

    std::uintmax_t size = std::filesystem::file_size(path);

    std::ifstream inFile(path, std::ios::binary);
    if (!inFile) {
        throw std::runtime_error("Could not open input file: " + path);
    }

    MetaInfo meta;
    meta.file_name = std::filesystem::path(path).filename().string();
    meta.file_length = static_cast<size_t>(size);
    meta.piece_length = PIECE_LENGTH;
    meta.ip = ip;
    meta.port = port;

    std::vector<char> buffer(PIECE_LENGTH);

    while (true) {
        inFile.read(buffer.data(), static_cast<std::streamsize>(PIECE_LENGTH));
        std::streamsize bytesRead = inFile.gcount();

        if (bytesRead <= 0) {
            break;
        }

        std::string piece(buffer.data(), static_cast<size_t>(bytesRead));
        meta.piece_hashes.push_back(simple_hash(piece));
    }

    inFile.close();

    write_meta_file(meta, newFile);
    return meta;
}

std::string read_piece(const std::string& filePath, const MetaInfo& meta, size_t pieceIndex) {
    if (pieceIndex >= meta.piece_hashes.size()) {
        throw std::runtime_error("Invalid piece index");
    }

    size_t offset = pieceIndex * meta.piece_length;
    if (offset >= meta.file_length) {
        throw std::runtime_error("Piece offset is outside file");
    }

    size_t remaining = meta.file_length - offset;
    size_t bytesToRead = (meta.piece_length < remaining) ? meta.piece_length : remaining;

    std::ifstream inFile(filePath, std::ios::binary);
    if (!inFile) {
        throw std::runtime_error("Could not open input file: " + filePath);
    }

    inFile.seekg(static_cast<std::streamoff>(offset), std::ios::beg);

    std::vector<char> buffer(bytesToRead);
    inFile.read(buffer.data(), static_cast<std::streamsize>(bytesToRead));

    std::streamsize bytesRead = inFile.gcount();
    if (static_cast<size_t>(bytesRead) != bytesToRead) {
        throw std::runtime_error("Could not read full piece from file");
    }

    return std::string(buffer.data(), bytesToRead);
}

void write_piece(const std::string& outputPath, const MetaInfo& meta, size_t pieceIndex, const std::string& data) {
    if (pieceIndex >= meta.piece_hashes.size()) {
        throw std::runtime_error("Invalid piece index");
    }

    size_t offset = pieceIndex * meta.piece_length;
    if (offset >= meta.file_length) {
        throw std::runtime_error("Piece offset is outside output file");
    }

    size_t remaining = meta.file_length - offset;
    size_t expectedSize = (meta.piece_length < remaining) ? meta.piece_length : remaining;

    if (data.size() != expectedSize) {
        throw std::runtime_error("Piece size does not match expected size");
    }

    std::fstream outFile(outputPath, std::ios::in | std::ios::out | std::ios::binary);

    if (!outFile) {
        std::ofstream createFile(outputPath, std::ios::binary);
        if (!createFile) {
            throw std::runtime_error("Could not create output file: " + outputPath);
        }
        createFile.close();

        outFile.open(outputPath, std::ios::in | std::ios::out | std::ios::binary);
        if (!outFile) {
            throw std::runtime_error("Could not reopen output file: " + outputPath);
        }
    }

    outFile.seekp(static_cast<std::streamoff>(offset), std::ios::beg);
    outFile.write(data.data(), static_cast<std::streamsize>(data.size()));

    if (!outFile) {
        throw std::runtime_error("Failed to write piece to output file");
    }
}

bool send_all(SOCKET sock, const char* data, int length) {
    int totalSent = 0;
    while (totalSent < length) {
        int sent = send(sock, data + totalSent, length - totalSent, 0);
        if (sent == SOCKET_ERROR || sent == 0) {
            return false;
        }
        totalSent += sent;
    }
    return true;
}

bool recv_all(SOCKET sock, char* data, int length) {
    int totalReceived = 0;
    while (totalReceived < length) {
        int received = recv(sock, data + totalReceived, length - totalReceived, 0);
        if (received == SOCKET_ERROR || received == 0) {
            return false;
        }
        totalReceived += received;
    }
    return true;
}

void init_winsock() {
    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        throw std::runtime_error("WSAStartup failed");
    }
}

void cleanup_winsock() {
    WSACleanup();
}

void prepare_output_file(const std::string& outputPath, size_t fileSize) {
    std::ofstream outFile(outputPath, std::ios::binary | std::ios::trunc);
    if (!outFile) {
        throw std::runtime_error("Could not create output file: " + outputPath);
    }

    if (fileSize > 0) {
        outFile.seekp(static_cast<std::streamoff>(fileSize - 1), std::ios::beg);
        char zero = '\0';
        outFile.write(&zero, 1);
    }
}

void run_seed(const std::string& inputFile, const std::string& metaFile) {
    MetaInfo meta = load_meta(metaFile);

    init_winsock();

    SOCKET serverSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSock == INVALID_SOCKET) {
        cleanup_winsock();
        throw std::runtime_error("Could not create server socket");
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(static_cast<u_short>(meta.port));

    if (inet_pton(AF_INET, meta.ip.c_str(), &serverAddr.sin_addr) != 1) {
        closesocket(serverSock);
        cleanup_winsock();
        throw std::runtime_error("Invalid IP address in metadata");
    }

    if (bind(serverSock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        closesocket(serverSock);
        cleanup_winsock();
        throw std::runtime_error("Bind failed");
    }

    if (listen(serverSock, 1) == SOCKET_ERROR) {
        closesocket(serverSock);
        cleanup_winsock();
        throw std::runtime_error("Listen failed");
    }

    std::cout << "Seeder listening on " << meta.ip << ":" << meta.port << "\n";

    sockaddr_in clientAddr{};
    int clientLen = sizeof(clientAddr);
    SOCKET clientSock = accept(serverSock, reinterpret_cast<sockaddr*>(&clientAddr), &clientLen);

    if (clientSock == INVALID_SOCKET) {
        closesocket(serverSock);
        cleanup_winsock();
        throw std::runtime_error("Accept failed");
    }

    std::cout << "Client connected successfully\n";

    while (true) {
        uint32_t pieceIndexNet = 0;

        if (!recv_all(clientSock, reinterpret_cast<char*>(&pieceIndexNet), sizeof(pieceIndexNet))) {
            break;
        }

        size_t pieceIndex = static_cast<size_t>(ntohl(pieceIndexNet));

        std::string piece = read_piece(inputFile, meta, pieceIndex);
        uint32_t pieceSizeNet = htonl(static_cast<uint32_t>(piece.size()));

        if (!send_all(clientSock, reinterpret_cast<const char*>(&pieceSizeNet), sizeof(pieceSizeNet))) {
            break;
        }

        if (!send_all(clientSock, piece.data(), static_cast<int>(piece.size()))) {
            break;
        }

        std::cout << "Sent piece " << pieceIndex << " (" << piece.size() << " bytes)\n";
    }

    closesocket(clientSock);
    closesocket(serverSock);
    cleanup_winsock();
}

void run_leech(const std::string& metaFile, const std::string& outputFile) {
    MetaInfo meta = load_meta(metaFile);

    prepare_output_file(outputFile, meta.file_length);

    init_winsock();

    SOCKET clientSock = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (clientSock == INVALID_SOCKET) {
        cleanup_winsock();
        throw std::runtime_error("Could not create client socket");
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(static_cast<u_short>(meta.port));

    if (inet_pton(AF_INET, meta.ip.c_str(), &serverAddr.sin_addr) != 1) {
        closesocket(clientSock);
        cleanup_winsock();
        throw std::runtime_error("Invalid IP address in metadata");
    }

    if (connect(clientSock, reinterpret_cast<sockaddr*>(&serverAddr), sizeof(serverAddr)) == SOCKET_ERROR) {
        closesocket(clientSock);
        cleanup_winsock();
        throw std::runtime_error("Connect failed");
    }

    std::cout << "Connected to seeder\n";

    for (size_t i = 0; i < meta.piece_hashes.size(); i++) {
        uint32_t pieceIndexNet = htonl(static_cast<uint32_t>(i));

        if (!send_all(clientSock, reinterpret_cast<const char*>(&pieceIndexNet), sizeof(pieceIndexNet))) {
            closesocket(clientSock);
            cleanup_winsock();
            throw std::runtime_error("Failed to send piece request");
        }

        uint32_t pieceSizeNet = 0;
        if (!recv_all(clientSock, reinterpret_cast<char*>(&pieceSizeNet), sizeof(pieceSizeNet))) {
            closesocket(clientSock);
            cleanup_winsock();
            throw std::runtime_error("Failed to receive piece size");
        }

        size_t pieceSize = static_cast<size_t>(ntohl(pieceSizeNet));
        std::vector<char> buffer(pieceSize);

        if (!recv_all(clientSock, buffer.data(), static_cast<int>(pieceSize))) {
            closesocket(clientSock);
            cleanup_winsock();
            throw std::runtime_error("Failed to receive piece data");
        }

        std::string piece(buffer.data(), pieceSize);
        std::string receivedHash = simple_hash(piece);

        if (receivedHash != meta.piece_hashes[i]) {
            closesocket(clientSock);
            cleanup_winsock();
            throw std::runtime_error("Hash mismatch on piece " + std::to_string(i));
        }

        write_piece(outputFile, meta, i, piece);
        std::cout << "Received and verified piece " << i << " (" << pieceSize << " bytes)\n";
    }

    closesocket(clientSock);
    cleanup_winsock();

    std::cout << "Download complete: " << outputFile << "\n";
}

int main(int argc, char* argv[]) {
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;

    if (argc < 2) {
        std::cerr << "Usage:\n";
        std::cerr << "  " << argv[0] << " decode <encoded_value>\n";
        std::cerr << "  " << argv[0] << " info <torrent_file>\n";
        std::cerr << "  " << argv[0] << " make_meta <input_file> <meta_file> [ip] [port]\n";
        std::cerr << "  " << argv[0] << " load_meta <meta_file>\n";
        std::cerr << "  " << argv[0] << " test_piece <meta_file> <input_file> <piece_index> <output_file>\n";
        std::cerr << "  " << argv[0] << " seed <input_file> <meta_file>\n";
        std::cerr << "  " << argv[0] << " leech <meta_file> <output_file>\n";
        return 1;
    }

    std::string command = argv[1];

    try {
        if (command == "decode") {
            if (argc < 3) {
                std::cerr << "Usage: " << argv[0] << " decode <encoded_value>\n";
                return 1;
            }

            std::string encoded_value = argv[2];
            BencodeValue decoded = decode_bencoded(encoded_value);
            std::cout << to_json(decoded).dump() << "\n";
        } else if (command == "info") {
            if (argc < 3) {
                std::cerr << "Usage: " << argv[0] << " info <torrent_file>\n";
                return 1;
            }

            print_torrent_info(argv[2]);
        } else if (command == "make_meta") {
            if (argc < 4) {
                std::cerr << "Usage: " << argv[0] << " make_meta <input_file> <meta_file> [ip] [port]\n";
                return 1;
            }

            std::string inputFile = argv[2];
            std::string metaFile = argv[3];
            std::string ip = (argc >= 5) ? argv[4] : "127.0.0.1";
            int port = (argc >= 6) ? std::stoi(argv[5]) : 9000;

            MetaInfo meta = make_meta(inputFile, metaFile, ip, port);
            print_meta_info(meta);
        } else if (command == "load_meta") {
            if (argc < 3) {
                std::cerr << "Usage: " << argv[0] << " load_meta <meta_file>\n";
                return 1;
            }

            MetaInfo meta = load_meta(argv[2]);
            print_meta_info(meta);
        } else if (command == "test_piece") {
            if (argc < 6) {
                std::cerr << "Usage: " << argv[0] << " test_piece <meta_file> <input_file> <piece_index> <output_file>\n";
                return 1;
            }

            MetaInfo meta = load_meta(argv[2]);
            std::string inputFile = argv[3];
            size_t pieceIndex = std::stoull(argv[4]);
            std::string outputFile = argv[5];

            std::string piece = read_piece(inputFile, meta, pieceIndex);
            write_piece(outputFile, meta, pieceIndex, piece);

            std::cout << "Read piece " << pieceIndex << " (" << piece.size() << " bytes)\n";
            std::cout << "Piece hash: " << simple_hash(piece) << "\n";
            std::cout << "Wrote piece to " << outputFile << "\n";
        } else if (command == "seed") {
            if (argc < 4) {
                std::cerr << "Usage: " << argv[0] << " seed <input_file> <meta_file>\n";
                return 1;
            }

            run_seed(argv[2], argv[3]);
        } else if (command == "leech") {
            if (argc < 4) {
                std::cerr << "Usage: " << argv[0] << " leech <meta_file> <output_file>\n";
                return 1;
            }

            run_leech(argv[2], argv[3]);
        } else {
            std::cerr << "Unknown command: " << command << "\n";
            return 1;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }

    return 0;
}