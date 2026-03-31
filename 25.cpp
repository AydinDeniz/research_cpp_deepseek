#include <sys/inotify.h>
#include <unistd.h>
#include <limits.h>
#include <cstdio>
#include <cstring>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 2) {
        printf("Usage: %s <directory>\n", argv[0]);
        return 1;
    }

    int fd = inotify_init();
    if (fd == -1) {
        perror("inotify_init");
        return 1;
    }

    int wd = inotify_add_watch(fd, argv[1], 
                              IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO);
    if (wd == -1) {
        perror("inotify_add_watch");
        close(fd);
        return 1;
    }

    printf("Watching directory: %s\n", argv[1]);
    printf("Press Ctrl+C to exit...\n");

    constexpr size_t BUF_LEN = (sizeof(inotify_event) + NAME_MAX + 1) * 10;
    char buffer[BUF_LEN];

    while (true) {
        ssize_t len = read(fd, buffer, BUF_LEN);
        if (len == -1) {
            perror("read");
            break;
        }

        for (char* ptr = buffer; ptr < buffer + len; ) {
            inotify_event* event = reinterpret_cast<inotify_event*>(ptr);
            
            if (event->mask & IN_CREATE) {
                printf("Created: %s/%s\n", argv[1], event->name);
            }
            if (event->mask & IN_DELETE) {
                printf("Deleted: %s/%s\n", argv[1], event->name);
            }
            if (event->mask & IN_MOVED_FROM) {
                printf("Moved from: %s/%s\n", argv[1], event->name);
            }
            if (event->mask & IN_MOVED_TO) {
                printf("Moved to: %s/%s\n", argv[1], event->name);
            }

            ptr += sizeof(inotify_event) + event->len;
        }
    }

    inotify_rm_watch(fd, wd);
    close(fd);
    return 0;
}