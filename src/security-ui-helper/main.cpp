// SPDX-License-Identifier: LGPL-2.1-only

// Privileged helper of lipstick-security-ui: answers systemd password requests and polkit authentication.
// NONMATCHING: main is 4 bytes short, register allocation differs.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include <dbus/dbus.h>

int main(int argc, char *argv[])
{
    char replyPassword[] = "/lib/systemd/systemd-reply-password";

    if (setuid(0) < 0)
        fprintf(stderr, "Error executing setuid()\n");

    if (argc > 2) {
        if (strcmp(argv[1], "--accept-ask-password") == 0) {
            char accept[] = "1";
            char *args[] = { replyPassword, accept, argv[2], nullptr };
            execve(replyPassword, args, environ);
        } else if (strcmp(argv[1], "--decline-ask-password") == 0) {
            char decline[] = "0";
            char *args[] = { replyPassword, decline, argv[2], nullptr };
            execve(replyPassword, args, environ);
        } else if (argc > 3 && strcmp(argv[1], "--authenticate-polkit") == 0) {
            char *end;
            unsigned long id = strtoul(argv[3], &end, 10);
            if (id != (unsigned long)-1 && *end == '\0') {
                DBusConnection *connection = dbus_bus_get(DBUS_BUS_SYSTEM, nullptr);
                if (connection) {
                    int result = 0;
                    DBusMessage *message = dbus_message_new_method_call(
                            "org.freedesktop.PolicyKit1",
                            "/org/freedesktop/PolicyKit1/Authority",
                            "org.freedesktop.PolicyKit1.Authority",
                            "AuthenticationAgentResponse");

                    const char *kind = "unix-user";
                    const char *key = "uid";
                    dbus_uint32_t uid = id;
                    DBusMessageIter iter, identity, details, entry, value;
                    dbus_message_iter_init_append(message, &iter);
                    dbus_message_iter_append_basic(&iter, DBUS_TYPE_STRING, &argv[2]);
                    dbus_message_iter_open_container(&iter, DBUS_TYPE_STRUCT, nullptr, &identity);
                    dbus_message_iter_append_basic(&identity, DBUS_TYPE_STRING, &kind);
                    dbus_message_iter_open_container(&identity, DBUS_TYPE_ARRAY, "{sv}", &details);
                    dbus_message_iter_open_container(&details, DBUS_TYPE_DICT_ENTRY, nullptr, &entry);
                    dbus_message_iter_append_basic(&entry, DBUS_TYPE_STRING, &key);
                    dbus_message_iter_open_container(&entry, DBUS_TYPE_VARIANT, "u", &value);
                    dbus_message_iter_append_basic(&value, DBUS_TYPE_UINT32, &uid);
                    dbus_message_iter_close_container(&entry, &value);
                    dbus_message_iter_close_container(&details, &entry);
                    dbus_message_iter_close_container(&identity, &details);
                    dbus_message_iter_close_container(&iter, &identity);

                    DBusError error;
                    dbus_error_init(&error);
                    DBusMessage *reply = dbus_connection_send_with_reply_and_block(connection, message, -1, &error);
                    if (!reply) {
                        // Prints the arguments, not the error: kept as in the original.
                        fprintf(stderr, "Polkit authentication error %s: %s\n", argv[0], argv[1]);
                        result = 1;
                    } else {
                        dbus_message_unref(reply);
                    }
                    dbus_message_unref(message);
                    dbus_connection_unref(connection);
                    return result;
                }
            }
        }
    }

    fprintf(stderr,
            "Usage: %s\n"
            "    --accept-ask-password <socket> |\n"
            "    --decline-ask-password <socket> |\n"
            "    --authenticate-polkit <cookie> <uid>",
            argv[0]);
    return 1;
}
