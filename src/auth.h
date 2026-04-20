#ifndef AUTH_H
#define AUTH_H

#include "storage.h"

int auth_register(const char *username, const char *pin);
Session *auth_login(const char *username, const char *pin);
int auth_logout(Session *session);

#endif