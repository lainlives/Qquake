// SPDX-FileCopyrightText: 2026 The Qquake Authors
// SPDX-License-Identifier: GPL-3.0-only

#include "bridge/bridge.h"

#include "proto/preamble.h"

#include <QFile>

#include <array>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstring>
#include <poll.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

namespace Qqk::Bridge
{
namespace
{
bool writeAll(int fd, const char *data, qsizetype size)
{
    qsizetype offset = 0;
    while (offset < size) {
        const ssize_t written = ::write(fd, data + offset, static_cast<size_t>(size - offset));
        if (written > 0) {
            offset += written;
            continue;
        }
        if (written < 0 && errno == EINTR) {
            continue;
        }
        return false;
    }
    return true;
}

int connectToDaemon(const QString &socketPath, int *outFd)
{
    const QByteArray encodedPath = QFile::encodeName(socketPath);
    sockaddr_un address {};
    address.sun_family = AF_UNIX;

    if (encodedPath.size() >= static_cast<qsizetype>(sizeof(address.sun_path))) {
        std::fprintf(stderr, "qqk bridge: socket path is too long: %s\n", encodedPath.constData());
        return 69;
    }
    std::memcpy(address.sun_path, encodedPath.constData(), static_cast<size_t>(encodedPath.size()) + 1);

    const int fd = ::socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) {
        std::fprintf(stderr, "qqk bridge: socket: %s\n", std::strerror(errno));
        return 74;
    }

    if (::connect(fd, reinterpret_cast<const sockaddr *>(&address), sizeof(address)) != 0) {
        std::fprintf(stderr, "qqk bridge: cannot connect to %s: %s\n", encodedPath.constData(), std::strerror(errno));
        ::close(fd);
        return 69;
    }

    *outFd = fd;
    return 0;
}
} // namespace

int run(const QString &socketPath)
{
    std::signal(SIGPIPE, SIG_IGN);

    int daemonFd = -1;
    const int connectResult = connectToDaemon(socketPath, &daemonFd);
    if (connectResult != 0) {
        return connectResult;
    }

    const QByteArray preamble = Qqk::Proto::bridgePreamble();
    if (!writeAll(STDOUT_FILENO, preamble.constData(), preamble.size())) {
        ::close(daemonFd);
        return 74;
    }

    pollfd descriptors[2] = {
        {STDIN_FILENO, POLLIN, 0},
        {daemonFd, POLLIN, 0},
    };
    std::array<char, 65536> buffer {};
    bool stdinOpen = true;

    while (stdinOpen || descriptors[1].fd >= 0) {
        const int ready = ::poll(descriptors, 2, -1);
        if (ready < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::fprintf(stderr, "qqk bridge: poll: %s\n", std::strerror(errno));
            ::close(daemonFd);
            return 74;
        }

        if (stdinOpen && (descriptors[0].revents & (POLLIN | POLLHUP | POLLERR)) != 0) {
            const ssize_t count = ::read(STDIN_FILENO, buffer.data(), buffer.size());
            if (count > 0) {
                if (!writeAll(daemonFd, buffer.data(), count)) {
                    ::close(daemonFd);
                    return 74;
                }
            } else if (count == 0) {
                stdinOpen = false;
                descriptors[0].fd = -1;
                ::shutdown(daemonFd, SHUT_WR);
            } else if (errno != EINTR) {
                std::fprintf(stderr, "qqk bridge: stdin: %s\n", std::strerror(errno));
                ::close(daemonFd);
                return 74;
            }
        }

        if (descriptors[1].fd >= 0 && (descriptors[1].revents & (POLLIN | POLLHUP | POLLERR)) != 0) {
            const ssize_t count = ::read(daemonFd, buffer.data(), buffer.size());
            if (count > 0) {
                if (!writeAll(STDOUT_FILENO, buffer.data(), count)) {
                    ::close(daemonFd);
                    return 0;
                }
            } else if (count == 0) {
                break;
            } else if (errno != EINTR) {
                std::fprintf(stderr, "qqk bridge: daemon: %s\n", std::strerror(errno));
                ::close(daemonFd);
                return 74;
            }
        }
    }

    ::close(daemonFd);
    return 0;
}
} // namespace Qqk::Bridge
