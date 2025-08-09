#ifndef app_config_h
#define app_config_h

#ifdef NDEBUG
   #define wsgDebug false
#else
   #define wsgDebug true
#endif


/**
 * 采用传入config配置文件。
 */
#define useDebugConfig false

#define wsgDebug false

#define wsgSystemClockDebug false

#define enableClientRateLimitCheck false

#ifndef UWS_USE_SIMDUTF
  #define UWS_USE_SIMDUTF 1
#endif

#define SEND_BATCH_MESSAGE_SIZE  32



#endif
