#ifndef CLIENT_H_
#define CLIENT_H_

#include "sys/msg.h"
#include "sys/ipc.h"

#include "api.h"

#define ALL_ACCESS_RIGHTS 0666
#define WAITING_MOD 0

#define MAX_INPUT_LEN 256
#define PAUSE_USEC 10000
#define GET_ID_ATTEMPTS 500

typedef struct ReceiveArgs_s {
  int msqid;
  long user_id;
} ReceiveArgs_t;

TransmissionPackage_t CreatePackage(long message_type, const char* receiver_name,
                                    const char* user_name, long user_id, const char* msg);

int RegisterUser(int msqid, const char* user_name, long* user_id);

long GetUserId(int msqid, const char* user_name, const char* receiver_name);

int SendMsg(int msqid, long receiver_id, const char* user_name, const char* msg);

int LogoutUser(int msqid, const char* user_name);

void* ReceiveLoop(void* arg);

#endif