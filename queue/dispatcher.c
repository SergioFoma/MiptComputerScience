#include <stdio.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>

#include "dispatcher.h"

/**
  There is a dispatcher. He creates a queue (client doesn't can do it) and forwards messages.

  Types of messages received (enum):
    1. kRegistration (1) - new user want to getting an id in queue
    2. kGetId (3) - dispatcher send a user id from DB
    3. kLogout (4)- user logout from queue
    4. kDispatcher (5) - messages from dispatcher
*/

int main() {

  key_t queue_key = ftok(QUEUE_FILE, QUEUE_PROJ_ID);
  int msqid = msgget(queue_key, IPC_CREAT | ALL_ACCESS_RIGHTS);

  if (queue_key == -1 || msqid == -1) {
    fprintf(stderr, "DISPATCHER: Error of creating a queue!\n");
    return 1;
  }

  TransmissionPackage_t received_package = {};

  DataBase_t* data_base = CreateDataBase();

  while (true) {
    ssize_t bytes_received = msgrcv(msqid, &received_package, MESSAGE_DATA_SZ, -kLogout, WAITING_MOD);

    if (bytes_received == -1) {
      fprintf(stderr, "DISPATCHER: Error of getting a message from the queue!\n");
      continue; // try next
    }

    int error_code = ChooseOption(msqid, &received_package, data_base);

    if (error_code != 0) {
      DestroyDataBase(data_base);
      msgctl(msqid, IPC_RMID, NULL);
      return error_code;
    }
  }

  DestroyDataBase(data_base);

  msgctl(msqid, IPC_RMID, NULL);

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

DataBase_t* CreateDataBase() { // constructor

  UserData_t** user_map = (UserData_t**)calloc(DB_INIT_CAP, sizeof(UserData_t*));
  if (!user_map) {
    fprintf(stderr, "DISPATCHER: Error of allocating user_map!\n");
    return NULL;
  }

  DataBase_t* data_base = (DataBase_t*)malloc(sizeof(DataBase_t));
  if (!data_base) {
    fprintf(stderr, "DISPATCHER: Error of allocating data base!\n");
    return NULL;
  }

  data_base->user_map = user_map;
  data_base->sz = 0;
  data_base->cap = DB_INIT_CAP;
  data_base->unique_id = UNIQ_ID_INIT_VAL;  // unique if 1 - it's dispatcher

  return data_base;
}

void DestroyDataBase(DataBase_t* data_base) {  // destructor
  if (!data_base) {
    return ;
  }

  size_t cap = data_base->cap;
  UserData_t** user_map = data_base->user_map;

  if (!user_map) {
    free(data_base);
    return ;
  }

  for (size_t ind = 0; ind < cap; ++ind) {
    if (user_map[ind]) {
      free(user_map[ind]);
    }
  }

  free(user_map);
  free(data_base);
}

int ChooseOption(int msqid, const TransmissionPackage_t* package, DataBase_t* data_base) {
  assert(package);

  long message_type = package->message_type;

  switch (message_type) {
    case kRegistration:
      return RegisterUser(msqid, package, data_base);
    case kGetId:
      return GetUserId(msqid, package, data_base);
    case kLogout:
      return DeleteUser(package, data_base);
    default:
      return 1;
  }

  return 0;
}

int RegisterUser(int msqid, const TransmissionPackage_t* package, DataBase_t* data_base) {
  assert(package);
  assert(data_base);

  if (ReallocDataBase(data_base) != 0) {
    return 1;
  }


  const char* user_name = package->message_data.user_name;

  if (FindUser(data_base, user_name)) {
    fprintf(stderr, "DISPATCHER: This user registered earlier!\n");
    return 1;
  }

  size_t unique_id = data_base->unique_id++;

  UserData_t* user_data = (UserData_t*)malloc(sizeof(UserData_t));
  if (!user_data) {
    fprintf(stderr, "Error of allocating user data!\n");
    return 1;
  }

  user_data->user_id = unique_id;
  strncpy(user_data->name, user_name, MAX_NAME_LEN - 1);
  user_data->name[MAX_NAME_LEN - 1] = '\0';
  data_base->user_map[data_base->sz++] = user_data;

  TransmissionPackage_t sending_package = CreatePackage(kDispatcher, user_name,  user_name,
                                                        unique_id, NULL);

  int error_code = msgsnd(msqid, &sending_package, MESSAGE_DATA_SZ, WAITING_MOD);
  if (error_code == -1) {
    fprintf(stderr, "DISPATCHER: Error of sending message!\n");
    return 1;
  }

  return 0;
}

/*
int SendMsg(int msqid, const TransmissionPackage_t* package, DataBase_t* data_base) {
  assert(data_base);
  assert(package);

  long receiver_id = package->message_type;

  TransmissionPackage_t sending_package = CreatePackage(receiver_id, NULL,  NULL,
                                                receiver_id, package->message_data.msg);

  int error_code = msgsnd(msqid, &sending_package, MESSAGE_DATA_SZ, WAITING_MOD);
  if (error_code == -1) {
    fprintf(stderr, "DISPATCHER: Error of sending message!\n");
    return 1;
  }

  return 0;
}
*/

int GetUserId(int msqid, const TransmissionPackage_t* package, DataBase_t* data_base) {
  assert(package);
  assert(data_base);

  const char* user_name = package->message_data.user_name;
  const char* receiver_name = package->message_data.receiver_name;

  UserData_t** receiver_data = FindUser(data_base, receiver_name);
  if (!receiver_data) {
    fprintf(stderr, "DISPATCHER: User %s not found!\n", receiver_name);
    return 1;
  }
  long receiver_id = (*receiver_data)->user_id;

  UserData_t** user_data = FindUser(data_base, user_name);
  if (!user_data) {
    fprintf(stderr, "DISPATCHER: User %s not found!\n", receiver_name);
    return 1;
  }
  long user_id = (*user_data)->user_id;

  TransmissionPackage_t sending_package = CreatePackage(user_id, user_name, user_name, receiver_id, NULL);

  int error_code = msgsnd(msqid, &sending_package, MESSAGE_DATA_SZ, WAITING_MOD);
  if (error_code == -1) {
    fprintf(stderr, "DISPATCHER: Error of sending message!\n");
    return 1;
  }

  return 0;
}

int DeleteUser(const TransmissionPackage_t* package, DataBase_t* data_base) {
  assert(package);
  assert(data_base);

  const char* user_name = package->message_data.user_name;

  UserData_t** user_data = FindUser(data_base, user_name);
  if (!user_data) {
    fprintf(stderr, "DISPATCHER: User %s not found\n!", user_name);
    return 1;
  }

  free(*user_data);
  *user_data = NULL;

  return 0;
}

int ReallocDataBase(DataBase_t* data_base) {
  assert(data_base);

  if (data_base->sz == data_base->cap - 1) {
    data_base->cap *= 2;
    data_base->user_map = (UserData_t**)realloc(data_base->user_map, data_base->cap * sizeof(UserData_t*));

    if (!data_base->user_map){
      fprintf(stderr, "DISPATCHER: Error of user map realloc!\n");
      return 1;
    }

    size_t cap = data_base->cap;
    for (size_t ind = data_base->sz; ind < cap; ++ind) {
      data_base->user_map[ind] = NULL;
    }
  }

  return 0;
}

UserData_t** FindUser(DataBase_t* data_base, const char* name) {
  assert(data_base);
  assert(name);

  UserData_t** user_map = data_base->user_map;
  size_t db_sz = data_base->sz;

  for (size_t ind = 0; ind < db_sz; ++ind) {
    if (user_map[ind] && strcmp(user_map[ind]->name, name) == 0) {
      return user_map + ind;
    }
  }

  return NULL;
}
