#include <crt_externs.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static const char *vpExtEnvValue(char *const env[], const char *name) {
    if (!env || !name)
        return NULL;
    size_t length = strlen(name);
    for (size_t i = 0; env[i]; i++) {
        if (strncmp(env[i], name, length) == 0 && env[i][length] == '=')
            return env[i] + length + 1;
    }
    return NULL;
}

static int vpExtInjectionDisabled(char *const env[]) {
    const char *disable = vpExtEnvValue(env, "DISABLE_TWEAKS");
    if (disable && strcmp(disable, "1") == 0)
        return 1;
    const char *safe = vpExtEnvValue(env, "_SafeMode");
    if (safe && strcmp(safe, "1") == 0)
        return 1;
    const char *msSafe = vpExtEnvValue(env, "_MSSafeMode");
    if (msSafe && strcmp(msSafe, "1") == 0)
        return 1;
    return 0;
}

static int vpExtIsBootstrapPath(const char *path, const char *root) {
    if (path && strncmp(path, "/var/jb/", 8) == 0)
        return 1;
    if (path && root && strncmp(root, "/private/var/", 13) == 0 &&
        strncmp(path, "/var/", 5) == 0)
        root += 8;
    size_t length = root ? strlen(root) : 0;
    return path && length && strncmp(path, root, length) == 0 && path[length] == '/';
}

static int vpExtIsAppPath(const char *path) {
    return path && path[0] == '/' && strstr(path, ".app/") != NULL;
}

static int vpExtIsExcludedDaemon(const char *name) {
    if (!name)
        return 1;
    static const char *const excluded[] = {
        "launchd",
        "xpcproxy",
        "vphoned",
        "logd",
        "notifyd",
        "usermanagerd",
        "DumpPanic",
    };
    for (size_t i = 0; i < sizeof(excluded) / sizeof(excluded[0]); i++) {
        if (strcmp(name, excluded[i]) == 0)
            return 1;
    }
    return 0;
}

static int vpExtOpenLog(void) {
    int fd = open("/var/mobile/Library/Caches/vphone-systemhook-ext.log",
                  O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0666);
    if (fd >= 0) {
        fchmod(fd, 0666);
        return fd;
    }
    const char *home = getenv("CFFIXED_USER_HOME");
    if (!home)
        home = getenv("HOME");
    if (!home)
        return -1;
    char path[PATH_MAX];
    int used = snprintf(path, sizeof(path), "%s/Library/Caches/vphone-systemhook-ext.log", home);
    if (used <= 0 || (size_t)used >= sizeof(path))
        return -1;
    return open(path, O_WRONLY | O_CREAT | O_APPEND | O_CLOEXEC, 0644);
}

static void vpExtEnsureRootHideLink(const char *root) {
    if (!root || !strstr(root, "/.jbroot-"))
        return;
    char linkPath[PATH_MAX];
    int used = snprintf(linkPath, sizeof(linkPath), "%s/usr/lib/.jbroot", root);
    if (used <= 0 || (size_t)used >= sizeof(linkPath))
        return;
    struct stat st;
    if (lstat(linkPath, &st) == 0)
        return;
    symlink(root, linkPath);
}

__attribute__((constructor)) static void vpSystemHookExtInit(void) {
    if (getpid() == 1)
        return;

    char path[PATH_MAX];
    uint32_t length = sizeof(path);
    if (_NSGetExecutablePath(path, &length) != 0)
        return;

    if (strcmp(path, "/usr/libexec/xpcproxy") == 0 ||
        strcmp(path, "/sbin/launchd") == 0)
        return;

    if (vpExtInjectionDisabled(*_NSGetEnviron()))
        return;

    const char *name = strrchr(path, '/');
    name = name ? name + 1 : path;
    if (vpExtIsExcludedDaemon(name))
        return;

    const char *root = getenv("VPHONE_JB_ROOT");
    if (!root || !*root)
        root = "/var/jb";

    // SystemHook-vphone-orig.dylib already loads TweakLoader.dylib for bootstrap
    // binaries and .app/ bundles.
    if (vpExtIsBootstrapPath(path, root) || vpExtIsAppPath(path))
        return;

    char loader[PATH_MAX];
    int used = snprintf(loader, sizeof(loader), "%s/usr/lib/TweakLoader.dylib", root);
    if (used <= 0 || (size_t)used >= sizeof(loader))
        return;

    if (access(loader, R_OK) != 0)
        return;

    vpExtEnsureRootHideLink(root);

    void *handle = dlopen(loader, RTLD_NOW | RTLD_LOCAL);
    int fd = vpExtOpenLog();
    if (fd >= 0) {
        const char *error = handle ? NULL : dlerror();
        dprintf(fd, "pid=%d path=%s root=%s tweakloader=%s\n",
                getpid(), path, root,
                handle ? "loaded" : (error ? error : "unknown error"));
        close(fd);
    }
}
