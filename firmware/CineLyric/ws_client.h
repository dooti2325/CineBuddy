#ifndef WS_CLIENT_H
#define WS_CLIENT_H

void wsSetup(const char* host, int port);
void wsLoop();
bool wsIsConnected();
void wsSendMediaAction(const char* action);

#endif // WS_CLIENT_H
