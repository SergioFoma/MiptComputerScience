#ifndef API_H_
#define API_H_

#define MAX_MSG_LEN 128
#define MAX_NAME_LEN 32

#define QUEUE_FILE "/tmp"       // ftok data
#define QUEUE_PROJ_ID 67        // ftok data

#define ALL_ACCESS_RIGHTS 0666  // queue access

typedef enum MessageTypes_e {
  kRegistration = 1,
  kGetId        = 2,
  kLogout       = 3,
  kDispatcher   = 4
} MessageTypes_t;

typedef struct MessageData_s {
  char msg[MAX_MSG_LEN];
  char receiver_name[MAX_NAME_LEN];
  char user_name[MAX_NAME_LEN];
  long user_id;
} MessageData_t;

typedef struct TransmissionPackage_s {
  long message_type;
  MessageData_t message_data;
} TransmissionPackage_t;

#define MESSAGE_DATA_SZ sizeof(MessageData_t)

#endif
