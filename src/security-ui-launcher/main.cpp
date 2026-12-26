#include <stdio.h>
#include <unistd.h>

int main()
{
    gid_t gid = getegid();
    if (setregid(gid, gid) < 0)
        fprintf(stderr, "Error executing setregid()\n");

    char path[] = "/usr/libexec/lipstick-security-ui";
    char *argv[] = { path, nullptr };
    execv(path, argv);
    return 1;
}
