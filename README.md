# Local P2P File Distribution Prototype

## What is this project?

This is a program written in C++ that shows how file sharing works in a peer-to-peer (P2P) system, like BitTorrent. It's for learning about operating systems concepts like file handling and data splitting. It only works on your local computer and is not for real file sharing. Note that this project is designed specifically for the Windows systems.

## What you need

- CMake (version 3.13 or newer)
- A C++ compiler that supports C++23 (like GCC 11+, Clang 14+, or MSVC 2022+)
- vcpkg (a tool to manage libraries)
- OpenSSL (a library for security, installed via vcpkg)

## How to build the program

1. Make sure vcpkg is installed and set up. You need to set the `VCPKG_ROOT` environment variable.
2. Run the build script:
   ```
   ./your_program.sh
   ```
   This will set up everything and build the program.

If you want to do it manually:

1. Open a terminal in the project folder.
2. Run: `cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE=${VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake`
3. Then: `cmake --build ./build`

The program will be in the `build/` folder as `bittorrent`.

## How to run the program

After building, type this in the terminal:

```
./build/bittorrent <command> [options]
```

## Commands

The program has 3 main commands:

### 1. decode

This decodes a special format called "bencoded" (used in torrents) and shows it as normal text.

Usage:

```
./build/bittorrent decode <text_to_decode>
```

Examples:

- `./build/bittorrent decode 4:spam` → outputs: "spam"
- `./build/bittorrent decode i42e` → outputs: 42
- `./build/bittorrent decode l4:spam4:eggse` → outputs: ["spam","eggs"]

### 2. info

This reads a .torrent file and shows basic info like the tracker URL and file size.

Usage:

```
./build/bittorrent info <torrent_file>
```

Example:

```
./build/bittorrent info sample.torrent
```

Outputs something like:

```
Tracker URL: http://example.com/announce
Length: 1024
```

### 3. make_meta

This creates a metadata file for a regular file. It splits the file into small pieces and makes a .meta file.

Usage:

```
./build/bittorrent make_meta <input_file> <output_meta_file> [ip] [port]
```

Examples:

- `./build/bittorrent make_meta myfile.txt myfile.meta`
- `./build/bittorrent make_meta myfile.txt myfile.meta 192.168.1.1 8080`

## Test Cases

Here are some simple tests to try:

### Decode tests:

- Good: `./build/bittorrent decode 4:spam` → "spam"
- Bad: `./build/bittorrent decode i03e` → Error message

### Info tests:

- Good: `./build/bittorrent info sample.torrent` → Shows info
- Bad: `./build/bittorrent info fake.torrent` → Error: file not found

### Make_meta tests:

- Good: Create a file, run make_meta, check if .meta file is made
- Bad: `./build/bittorrent make_meta nonexistent.txt meta.meta` → Error: file not found

## Notes

- This project currently works only on Windows because it uses `winsock2` for networking.
- This is just for learning, not for real use.
- It uses simple hashing, not the real BitTorrent kind.
- If something goes wrong, check the error messages.
