#include <stdio.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <pthread.h>

#include "client.h"

long found_id = 0;
pthread_mutex_t found_id_mutex = PTHREAD_MUTEX_INITIALIZER;

int main() {

  key_t queue_key = ftok(QUEUE_FILE, QUEUE_PROJ_ID);
  int msqid = msgget(queue_key, ALL_ACCESS_RIGHTS);

  if (queue_key == -1 || msqid == -1) {
    fprintf(stderr, "CLIENT: Error of connecting to the queue!\n");
    return 1;
  }

  char line[MAX_INPUT_LEN] = {};
  char user_name[MAX_NAME_LEN] = {};
  long user_id = 0;

  printf("Enter #<Name> to register:\n");
  if (!fgets(line, MAX_INPUT_LEN, stdin)) {
    return 1;
  }
  line[strcspn(line, "\n")] = '\0';

  if (line[0] != '#' || line[1] == '\0') {
    fprintf(stderr, "CLIENT: Expected #<Name>!\n");
    return 1;
  }
  strncpy(user_name, line + 1, MAX_NAME_LEN - 1);

  if (RegisterUser(msqid, user_name, &user_id) != 0) {
    return 1;
  }
  printf("Registered with id %ld\n", user_id);

  ReceiveArgs_t receive_args = {msqid, user_id};
  pthread_t receiver_thread;
  if (pthread_create(&receiver_thread, NULL, ReceiveLoop, &receive_args) != 0) {
    fprintf(stderr, "CLIENT: Error of creating receiver thread!\n");
    return 1;
  }

  while (true) {
    if (!fgets(line, MAX_INPUT_LEN, stdin)) {
      break;
    }
    line[strcspn(line, "\n")] = '\0';

    if (strcmp(line, "##") == 0) {
      break;
    }

    char* separator = strchr(line, '#');
    if (!separator) {
      fprintf(stderr, "CLIENT: Expected <Name>#<Message>!\n");
      continue;
    }
    *separator = '\0';

    const char* receiver_name = line;
    const char* msg = separator + 1;

    if (receiver_name[0] == '\0' || msg[0] == '\0') {
      fprintf(stderr, "CLIENT: Expected <Name>#<Message>!\n");
      continue;
    }

    long receiver_id = GetUserId(msqid, user_name, receiver_name);
    if (receiver_id == -1) {
      fprintf(stderr, "CLIENT: User %s not found!\n", receiver_name);
      continue;
    }

    SendMsg(msqid, receiver_id, user_name, msg);
  }

  LogoutUser(msqid, user_name);
  pthread_cancel(receiver_thread);
  pthread_join(receiver_thread, NULL);

  return 0;
}

TransmissionPackage_t CreatePackage(long message_type, const char* receiver_name,
                                    const char* user_name, long user_id, const char* msg) {

  MessageData_t message_data = {.user_id = user_id};

  if (receiver_name) {
    strncpy(message_data.receiver_name, receiver_name, MAX_NAME_LEN - 1);
  }

  if (user_name) {
    strncpy(message_data.user_name, user_name, MAX_NAME_LEN - 1);
  }

  if (msg) {
    memcpy(message_data.msg, msg, MAX_MSG_LEN);
  }

  TransmissionPackage_t package = {message_type, message_data};

  return package;
}

int RegisterUser(int msqid, const char* user_name, long* user_id) {
  assert(user_name);
  assert(user_id);

  TransmissionPackage_t package = CreatePackage(kRegistration, NULL, user_name, 0, NULL);
  if (msgsnd(msqid, &package, MESSAGE_DATA_SZ, WAITING_MOD) == -1) {
    fprintf(stderr, "CLIENT: Error of sending message!\n");
    return 1;
  }

  TransmissionPackage_t received_package = {};
  while (true) {
    if (msgrcv(msqid, &received_package, MESSAGE_DATA_SZ, kDispatcher, WAITING_MOD) == -1) {
      fprintf(stderr, "CLIENT: Error of getting a message from the queue!\n");
      return 1;
    }

    if (strcmp(received_package.message_data.user_name, user_name) == 0) {
      *user_id = received_package.message_data.user_id;
      return 0;
    }

    if (msgsnd(msqid, &received_package, MESSAGE_DATA_SZ, WAITING_MOD) == -1) {
      fprintf(stderr, "CLIENT: Error of sending message!\n");
      return 1;
    }
    usleep(PAUSE_USEC);
  }
}

long GetUserId(int msqid, const char* user_name, const char* receiver_name) {
  assert(user_name);
  assert(receiver_name);

  TransmissionPackage_t package = CreatePackage(kGetId, receiver_name, user_name, 0, NULL);
  if (msgsnd(msqid, &package, MESSAGE_DATA_SZ, WAITING_MOD) == -1) {
    fprintf(stderr, "CLIENT: Error of sending message!\n");
    return -1;
  }

  for (int attempt = 0; attempt < GET_ID_ATTEMPTS; ++attempt) {
    pthread_mutex_lock(&found_id_mutex);
    long id = found_id;
    found_id = 0;
    pthread_mutex_unlock(&found_id_mutex);

    if (id != 0) {
      return id;
    }
    usleep(PAUSE_USEC);
  }

  return -1;
}

int SendMsg(int msqid, long receiver_id, const char* user_name, const char* msg) {
  assert(user_name);
  assert(msg);

  char msg_buf[MAX_MSG_LEN] = {};
  strncpy(msg_buf, msg, MAX_MSG_LEN - 1);

  TransmissionPackage_t package = CreatePackage(receiver_id, NULL, user_name, receiver_id, msg_buf);
  if (msgsnd(msqid, &package, MESSAGE_DATA_SZ, WAITING_MOD) == -1) {
    fprintf(stderr, "CLIENT: Error of sending message!\n");
    return 1;
  }

  return 0;
}

int LogoutUser(int msqid, const char* user_name) {
  assert(user_name);

  TransmissionPackage_t package = CreatePackage(kLogout, NULL, user_name, 0, NULL);
  if (msgsnd(msqid, &package, MESSAGE_DATA_SZ, WAITING_MOD) == -1) {
    fprintf(stderr, "CLIENT: Error of sending message!\n");
    return 1;
  }

  return 0;
}

void* ReceiveLoop(void* arg) {
  assert(arg);

  ReceiveArgs_t* receive_args = (ReceiveArgs_t*)arg;
  TransmissionPackage_t received_package = {};

  while (true) {
    ssize_t bytes_received = msgrcv(receive_args->msqid, &received_package, MESSAGE_DATA_SZ,
                                  receive_args->user_id, WAITING_MOD);
    if (bytes_received == -1) {
      fprintf(stderr, "CLIENT: Error of getting a message from the queue!\n");
      return NULL;
    }

    if (received_package.message_data.msg[0] == '\0') {
      pthread_mutex_lock(&found_id_mutex);
      found_id = received_package.message_data.user_id;
      pthread_mutex_unlock(&found_id_mutex);
      continue;
    }

    printf("%s: %s\n", received_package.message_data.user_name, received_package.message_data.msg);
  }

  return NULL;
}
