/*
    SPDX-FileCopyrightText: 2007-2008 Robert Knight <robertknight@gmail.com>
    SPDX-FileCopyrightText: 1997, 1998 Lars Doelle <lars.doelle@on-line.de>

    SPDX-License-Identifier: GPL-2.0-or-later

    Modified for Qquake: Windows, Flatpak/KSandbox, and Konsole debug paths
    were removed; the Linux PTY wrapper is retained. See UPSTREAM.md.
*/

#ifndef QQK_THIRD_PARTY_KONSOLE_PTY_H
#define QQK_THIRD_PARTY_KONSOLE_PTY_H

#include <QProcess>
#include <QSize>

#include <KPtyProcess>

namespace Konsole
{
/**
 * Starts a process on a PTY, sends and receives terminal bytes, and resizes
 * the terminal window.
 *
 * Qquake uses this headless wrapper in the daemon. It is based on Konsole's
 * Pty class, trimmed to the Linux path needed by the daemon.
 */
class Pty : public KPtyProcess
{
    Q_OBJECT

public:
    explicit Pty(QObject *parent = nullptr);
    explicit Pty(int ptyMasterFd, QObject *parent = nullptr);
    ~Pty() override;

    /**
     * Starts @p program with @p arguments. @p environment contains
     * key=value pairs layered over the inherited environment. Returns 0 on
     * success and -1 on failure.
     */
    int start(const QString &program, const QStringList &arguments, const QStringList &environment);

    /** Writes terminal input to the PTY. */
    void sendData(const QByteArray &data);

    /** Sets the character grid and optional pixel size of the PTY. */
    void setWindowSize(int columns, int lines, int width, int height);

    QSize windowSize() const;
    QSize pixelSize() const;

    /** Sets the shell's initial working directory. */
    void setInitialWorkingDirectory(const QString &dir);

    void setFlowControlEnabled(bool on);
    bool flowControlEnabled() const;

    void setUtf8Mode(bool on);

    void setEraseChar(char eraseChar);
    char eraseChar() const;

    /** Returns the foreground process group, or 0 if unavailable. */
    int foregroundProcessGroup() const;

    /** Returns the shell process id. */
    int shellProcessId() const;

    /** Closes the PTY master. */
    void closePty();

Q_SIGNALS:
    /** Emitted when the terminal process produces output. */
    void receivedData(const char *buffer, int length);

private Q_SLOTS:
    void dataReceived();

private:
    void init();

    int _windowColumns = 0;
    int _windowLines = 0;
    int _windowWidth = 0;
    int _windowHeight = 0;
    char _eraseChar = 0;
    bool _xon = true;
    bool _utf8 = true;
    QString _workingDirectory;
};
} // namespace Konsole

#endif // QQK_THIRD_PARTY_KONSOLE_PTY_H
