/*
    SPDX-FileCopyrightText: 2007-2008 Robert Knight <robertknight@gmail.com>
    SPDX-FileCopyrightText: 1997, 1998 Lars Doelle <lars.doelle@on-line.de>

    SPDX-License-Identifier: GPL-2.0-or-later

    Modified for Qquake: see UPSTREAM.md.
*/

#include "Pty.h"

#include <QProcessEnvironment>
#include <QStringList>

#include <KPtyDevice>

#include <csignal>
#include <cstring>
#include <termios.h>
#include <unistd.h>
#include <utility>

namespace Konsole
{
Pty::Pty(QObject *parent) : Pty(-1, parent)
{ }

Pty::Pty(int masterFd, QObject *parent) : KPtyProcess(masterFd, parent)
{
    init();
}

Pty::~Pty() = default;

void Pty::init()
{
    // Preserve KPtyProcess's child-process setup, then restore default signal
    // handling so terminal applications receive Ctrl+C and similar signals.
    auto parentChildProcModifier = KPtyProcess::childProcessModifier();
    setChildProcessModifier([parentChildProcModifier = std::move(parentChildProcModifier)]() {
        if (parentChildProcModifier) {
            parentChildProcModifier();
        }

        struct sigaction action;
        std::memset(&action, 0, sizeof(action));
        sigemptyset(&action.sa_mask);
        action.sa_handler = SIG_DFL;
        action.sa_flags = 0;
        for (int signal = 1; signal < NSIG; ++signal) {
            sigaction(signal, &action, nullptr);
        }
    });

    setEraseChar(_eraseChar);
    setFlowControlEnabled(_xon);
    setUtf8Mode(_utf8);
    setWindowSize(_windowColumns, _windowLines, _windowWidth, _windowHeight);

    // A daemon is not a login session; avoid utmp dependency in containers.
    setUseUtmp(false);
    setPtyChannels(KPtyProcess::AllChannels);

    connect(pty(), &KPtyDevice::readyRead, this, &Pty::dataReceived);
}

int Pty::start(const QString &program, const QStringList &arguments, const QStringList &environment)
{
    clearProgram();
    setProgram(program, arguments);

    QProcessEnvironment processEnvironment = QProcessEnvironment::systemEnvironment();
    for (const QString &pair : environment) {
        const int separator = pair.indexOf(QLatin1Char('='));
        if (separator > 0) {
            processEnvironment.insert(pair.left(separator), pair.mid(separator + 1));
        }
    }

    if (!processEnvironment.contains(QStringLiteral("TERM"))) {
        processEnvironment.insert(QStringLiteral("TERM"), QStringLiteral("xterm-256color"));
    }
    processEnvironment.insert(QStringLiteral("TERM_PROGRAM"), QStringLiteral("qqk"));

    if (!_workingDirectory.isEmpty()) {
        setWorkingDirectory(_workingDirectory);
        processEnvironment.insert(QStringLiteral("PWD"), _workingDirectory);
    }

    setProcessEnvironment(processEnvironment);
    KProcess::start();

    return waitForStarted(5000) ? 0 : -1;
}

void Pty::sendData(const QByteArray &data)
{
    if (!data.isEmpty()) {
        pty()->write(data);
    }
}

void Pty::dataReceived()
{
    const QByteArray data = pty()->readAll();
    if (!data.isEmpty()) {
        Q_EMIT receivedData(data.constData(), static_cast<int>(data.size()));
    }
}

void Pty::setWindowSize(int columns, int lines, int width, int height)
{
    _windowColumns = columns;
    _windowLines = lines;
    _windowWidth = width;
    _windowHeight = height;

    if (pty()->masterFd() >= 0) {
        pty()->setWinSize(_windowLines, _windowColumns, _windowHeight, _windowWidth);
    }
}

QSize Pty::windowSize() const
{
    return {_windowColumns, _windowLines};
}

QSize Pty::pixelSize() const
{
    return {_windowWidth, _windowHeight};
}

void Pty::setFlowControlEnabled(bool enable)
{
    _xon = enable;

    if (pty()->masterFd() < 0) {
        return;
    }

    struct termios ttmode;
    pty()->tcGetAttr(&ttmode);
    if (enable) {
        ttmode.c_iflag |= IXON;
    } else {
        ttmode.c_iflag &= ~IXON;
    }
    pty()->tcSetAttr(&ttmode);
}

bool Pty::flowControlEnabled() const
{
    if (pty()->masterFd() < 0) {
        return _xon;
    }

    struct termios ttmode;
    pty()->tcGetAttr(&ttmode);
    return (ttmode.c_iflag & IXON) != 0;
}

void Pty::setUtf8Mode(bool enable)
{
#if defined(IUTF8)
    _utf8 = enable;

    if (pty()->masterFd() < 0) {
        return;
    }

    struct termios ttmode;
    pty()->tcGetAttr(&ttmode);
    if (enable) {
        ttmode.c_iflag |= IUTF8;
    } else {
        ttmode.c_iflag &= ~IUTF8;
    }
    pty()->tcSetAttr(&ttmode);
#else
    Q_UNUSED(enable)
#endif
}

void Pty::setEraseChar(char eraseChar)
{
    _eraseChar = eraseChar;

    if (pty()->masterFd() < 0) {
        return;
    }

    struct termios ttmode;
    pty()->tcGetAttr(&ttmode);
    ttmode.c_cc[VERASE] = eraseChar;
    pty()->tcSetAttr(&ttmode);
}

char Pty::eraseChar() const
{
    if (pty()->masterFd() < 0) {
        return _eraseChar;
    }

    struct termios ttyAttributes;
    pty()->tcGetAttr(&ttyAttributes);
    return static_cast<char>(ttyAttributes.c_cc[VERASE]);
}

void Pty::setInitialWorkingDirectory(const QString &dir)
{
    _workingDirectory = dir;

    if (_workingDirectory.length() > 1 && _workingDirectory.endsWith(QLatin1Char('/'))) {
        _workingDirectory.chop(1);
    }

    setWorkingDirectory(_workingDirectory);
}

int Pty::foregroundProcessGroup() const
{
    const int masterFd = pty()->masterFd();
    if (masterFd < 0) {
        return 0;
    }

    const int foregroundPid = tcgetpgrp(masterFd);
    return foregroundPid == -1 ? 0 : foregroundPid;
}

int Pty::shellProcessId() const
{
    return processId();
}

void Pty::closePty()
{
    pty()->close();
}
} // namespace Konsole
