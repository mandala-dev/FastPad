#pragma once

#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <cerrno>
#include <initializer_list>

class LauncherWait
{
public:
    explicit LauncherWait(int descriptor) : descriptor(descriptor) {}
    LauncherWait(const LauncherWait&) = delete;
    LauncherWait& operator=(const LauncherWait&) = delete;

    // A cold launch can outlive the invoking pipeline after its requested tabs close.
    void detachStreams()
    {
        int null = open("/dev/null", O_RDWR | O_CLOEXEC);
        if (null < 0) return;
        for (int stream : {STDIN_FILENO, STDOUT_FILENO, STDERR_FILENO})
            if (stream != null) dup2(null, stream);
        if (null > STDERR_FILENO) close(null);
    }

    void finish(int status)
    {
        if (descriptor < 0) return;
#ifdef __APPLE__
        constexpr int sendFlags = 0; // SO_NOSIGPIPE is set when the launcher creates the socket.
#else
        constexpr int sendFlags = MSG_NOSIGNAL;
#endif
        while (send(descriptor, &status, sizeof(status), sendFlags) < 0 && errno == EINTR) {}
        close(descriptor);
        descriptor = -1;
    }

private:
    int descriptor;
};
