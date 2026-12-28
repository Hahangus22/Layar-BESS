// ============================================
// Define Credential
// ============================================

#define SERVER_URL          "mqtt.elbisolo.id"
#define SERVER_PORT         1883

#define SERVER_CLIENT_ID    "Bess-PakTegar"
#define SERVER_AUTH_USER    "dev"
#define SERVER_AUTH_PASS    "administrator"

#define SERVER_PUB_TOPIC    "Bess-PakTegar/sensor-dev"

#define GPS_XTRA_URL        "http://xtrapath3.izatcloud.net/xtra3grc.bin"

#ifdef TEST_GET_API
  #define TEST_GET_URL      "https://raw.githubusercontent.com/SuryaAssistant/SuryaAssistant.github.io/refs/heads/main/test/get.html"
  #define TEST_GET_APN      "internet"
#endif

#ifdef PROD_VERSION
  #define PROD_APN          "internet"
  #define PROD_CNMP         38
#endif