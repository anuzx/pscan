# pscan

A lightweight concurrent TCP port scanner written in C.

`pscan` scans an IPv4 address across a specified port range. It uses non-blocking TCP sockets and `poll()` to monitor multiple connection attempts concurrently.

## Benchmark

Scanned **1,000 TCP ports on localhost (`127.0.0.1`) in approximately 30 ms**.

| Metric | Result |
|---|---:|
| Target | `127.0.0.1` |
| Ports scanned | 1,000 |
| Maximum concurrent connections | 100 |
| Execution time | ~30 ms |

*Measured locally using the `time` command. Actual performance depends on the machine, operating system, and network conditions.*

## Features

- **Non-blocking sockets:** Uses `fcntl()` with `O_NONBLOCK` so connection attempts do not block while waiting for a response.
- **I/O multiplexing:** Uses `poll()` to monitor multiple sockets and identify when connection attempts are ready.
- **Connection verification:** Uses `getsockopt()` with `SO_ERROR` to determine whether a non-blocking connection succeeded or failed.
- **Concurrent scanning:** Handles up to 100 pending connection attempts at a time, processing larger port ranges in batches.
- **Error handling:** Handles socket creation failures, invalid addresses, connection errors, interrupted `poll()` calls, and connection timeouts.
- **HTTP banner grabbing:** Sends an HTTP `HEAD` request and reads the server response headers.
- **SSH banner grabbing:** Reads the SSH server identification string.
- **Configurable port ranges:** Accepts an IPv4 address and custom starting and ending ports through command-line arguments.

## Usage

### 1. Clone the repository

```bash
git clone https://github.com/anuzx/pscan.git
cd pscan
```

### 2. Build the project

```bash
make
```

The executable is created at:

```text
build/main
```

### 3. Run the scanner

```bash
./build/main <IP> <START_PORT> <END_PORT>
```

For example:

```bash
./build/main 127.0.0.1 20 8080
```

The scanner reports whether each port is open, closed, timed out, or encountered an error.

### 4. Scan 1,000 ports and measure performance

```bash
time ./build/main 127.0.0.1 1 1000
```

Example benchmark output:

```text
real    0m0.030s
user    0m0.001s
sys     0m0.029s
```

The scanner processes this range in batches of up to 100 pending connections.

### 5. Run using the Makefile

```bash
make run IP=127.0.0.1 START=20 END=8080
```

To display only open ports:

```bash
make run IP=127.0.0.1 START=20 END=8080 | grep "OPEN"
```

Run without `grep` to see HTTP and SSH banner output.

## Project Structure

```text
pscan/
├── include/
│   ├── banner.h
│   └── scanner.h
│
├── src/
│   ├── main.c
│   ├── scanner.c
│   └── banner.c
│
├── build/
│
└── Makefile
```

| File | Responsibility |
|---|---|
| `main.c` | Parses and validates command-line arguments. |
| `scanner.c` | Implements TCP scanning, non-blocking connections, and `poll()`. |
| `banner.c` | Implements HTTP and SSH banner grabbing. |
| `scanner.h` | Declares the scanner interface. |
| `banner.h` | Declares the banner-grabbing functions. |
| `Makefile` | Builds and runs the project. |

---

**Note:** Only scan systems and networks you own or have explicit permission to test.
