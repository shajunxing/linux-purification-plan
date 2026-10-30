/*
init.c - simple interactive shell running as init
Copyright 2024-2026 ShaJunXing <shajunxing@hotmail.com>

This program is free software: you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, either version 3 of the License, or (at your option) any later version.

This program is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for more details.

You should have received a copy of the GNU General Public License along with this program. If not, see <https://www.gnu.org/licenses/>.
*/

/* 最简单版本 */
// #include <unistd.h>
// int main() {
// const char greetings[] = "Hello from world's simplest init";
// write(STDOUT_FILENO, greetings, sizeof greetings);
// for(;;) pause();
// return 0;
// }

#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <limits.h> /* realpath */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/reboot.h>
#include <sys/stat.h> /* mkdir */
#include <sys/syscall.h>
#include <sys/sysinfo.h>
#include <sys/types.h>
#include <time.h>
#include <unistd.h>
#ifndef countof
    #define countof(__arg_array) (sizeof(__arg_array) / sizeof((__arg_array)[0]))
#endif
#define print_error() \
    printf("%s:%d:%s: %d: %s\n", __FILE__, __LINE__, __func__, errno, strerror(errno))
#define die() do {\
    print_error();\
    exit(EXIT_FAILURE);\
} while(0)
static void cd(const char *arg) {
    if (chdir(arg) < 0) print_error();
}
static void dir(const char *arg) {
    char *path = realpath(*arg ? arg : ".", NULL);
    if (!path) {print_error(); return;}
    DIR *dp = opendir(path);
    if (!dp) {free(path); print_error(); return;}
    struct dirent *de = NULL;
    printf("Directory of %s\n", path);
    int total_files = 0;
    long total_bytes = 0;
    while ((de = readdir(dp)) != NULL) {
        struct stat st = {};
        if (fstatat(dirfd(dp), de->d_name, &st, 0) < 0) print_error();
        struct tm tm = {};
        if (localtime_r(&st.st_mtime, &tm) == NULL) print_error();
        char ts[32] = {};
        strftime(ts, sizeof ts, "%Y/%m/%d %H:%M", &tm);
        if (de->d_type == DT_REG) {
            printf("%s %4o %3u %3u %10ld %s\n", ts, st.st_mode & 07777, st.st_uid, st.st_gid, st.st_size, de->d_name);
            total_files++;
            total_bytes += st.st_size;
        } else {
            static const char *typestrs[] = {
                [DT_BLK] = "       BLK",
                [DT_CHR] = "       CHR",
                [DT_DIR] = "<DIR>     ",
                [DT_FIFO] = "      FIFO",
                [DT_LNK] = "       LNK",
                [DT_SOCK] = "      SOCK",
                [DT_UNKNOWN] = "         ?",
            };
            const char *typestr = (de->d_type < countof(typestrs)) ? typestrs[de->d_type] : typestrs[DT_UNKNOWN];
            if (!typestr) typestr = typestrs[DT_UNKNOWN];
            printf("%s %4o %3u %3u %s %s\n", ts, st.st_mode & 07777, st.st_uid, st.st_gid, typestr, de->d_name);
        }
    }
    printf("%d File(s)    %ld Bytes\n", total_files, total_bytes);
    closedir(dp);
    free(path);
}
static void del(const char *arg) {
    if (unlink(arg) < 0) print_error();
}
static void md(const char *arg) {
    if (mkdir(arg, 0777) < 0) print_error();
}
static void mem(const char *arg) {
    struct sysinfo si;
    if (syscall(SYS_sysinfo, &si) < 0) { print_error(); return;}
    printf(" Total memory: %llu\n", (unsigned long long)si.totalram * si.mem_unit);
    printf("  Free memory: %llu\n", (unsigned long long)si.freeram * si.mem_unit);
    printf("Shared memory: %llu\n", (unsigned long long)si.sharedram * si.mem_unit);
    printf("Buffer memory: %llu\n", (unsigned long long)si.bufferram * si.mem_unit);
    printf("   Total swap: %llu\n", (unsigned long long)si.totalswap * si.mem_unit);
    printf("    Free swap: %llu\n", (unsigned long long)si.freeswap * si.mem_unit);
}
static void poweroff(const char *arg) {
    sync();
    if (reboot(RB_POWER_OFF) < 0) print_error();
}
static void rd(const char *arg) {
    if (rmdir(arg) < 0) print_error();
}
static void _reboot(const char *arg) {
    sync();
    if (reboot(RB_AUTOBOOT) < 0) print_error();
}
static const struct {
    const char *cmd;
    void (*func)(const char *);
} cmd_table[] = {
    {"cd", cd},
    {"dir", dir},
    {"del", del},
    {"md", md},
    {"mem", mem},
    {"poweroff", poweroff},
    {"rd", rd},
    {"reboot", _reboot},
};
int main() {
    if (syscall(SYS_syslog, 6, 0, 0) < 0) die(); /* 关闭内核控制台日志 */
    char buf[PATH_MAX];
    puts("World's simplest shell.");
    for (;;) {
        char *cwd = getcwd(buf, sizeof buf);
        if (!cwd) die();
        fputs(buf, stdout);
        fputs("> ", stdout);
        fflush(stdout);
        char *line = fgets(buf, sizeof buf, stdin);
        if (!line) die();
        size_t len = strlen(line);
        if (len && line[len - 1] == '\n') {line[len - 1] = '\0'; len--;};
        if (!len) continue;
        bool matched = false;
        for (int i = 0; i < countof(cmd_table); i++) {
            typeof(cmd_table[0]) *cmd_entry = cmd_table + i;
            const char *p1 = cmd_entry->cmd, *p2 = buf;
            while (*p1 && *p1 == *p2) {p1++; p2++;}
            if (*p1 == '\0' && (*p2 == '\0' || isspace(*p2))) { /* matched */
                while (isspace(*p2)) p2++; /* skip whitespace */
                // printf("%s: \"%s\"\n", cmd_entry->cmd, p2);
                cmd_entry->func(p2);
                matched = true;
                break;
            }
        }
        if (!matched) {
            printf("'%s' is not recognized as an internal or external command.\nAvailable commands are: ", buf);
            for (int i = 0; i < countof(cmd_table); i++) {
                if (i) fputs(", ", stdout);
                fputs(cmd_table[i].cmd, stdout);
            }
            putchar('\n');
        }
    }
    return EXIT_SUCCESS;
}

