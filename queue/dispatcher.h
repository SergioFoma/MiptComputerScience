#ifndef DISPATCHER_H_
#define DISPATCHER_H_

#include "sys/msg.h"
#include "sys/ipc.h"

#include "api.h"

#define WAITING_MOD 0           // if queue is empty or fully - waiting the first message

#define DISPATCHER_ID 1         // mtype

#define DB_INIT_CAP 10
#define UNIQ_ID_INIT_VAL 100

typedef struct UserData_s {
  long user_id;
  char name[MAX_NAME_LEN];
} UserData_t;

typedef struct DataBase_s {
  UserData_t** user_map;
  size_t sz;
  size_t cap;
  size_t unique_id;
} DataBase_t;

TransmissionPackage_t CreatePackage(long message_type, const char* receiver_name,
                                    const char* user_name, long user_id, const char* msg);

DataBase_t* CreateDataBase(); // constructor

void DestroyDataBase(DataBase_t* data_base);  // destructor

int ChooseOption(int msqid, const TransmissionPackage_t* package, DataBase_t* data_base);

int RegisterUser(int msqid, const TransmissionPackage_t* package, DataBase_t* data_base);

int SendMsg(int msqid, const TransmissionPackage_t* package, DataBase_t* data_base);

int GetUserId(int msqid, const TransmissionPackage_t* package, DataBase_t* data_base);

int DeleteUser(const TransmissionPackage_t* package, DataBase_t* data_base);

int ReallocDataBase(DataBase_t* data_base);

UserData_t** FindUser(DataBase_t* data_base, const char* name);


#endif
