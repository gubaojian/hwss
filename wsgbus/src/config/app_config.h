#ifndef app_config_h
#define app_config_h

#ifdef NDEBUG
   #define wsgDebug false
   #define wsgBusDebug false
#else
   #define wsgDebug true
   #define wsgBusDebug true
#endif

#ifdef NDEBUG
   #define wsgBusSlotDebug  false
#else
   #define wsgBusSlotDebug  true
#endif


/**
 * 采用传入config配置文件。
 */
#define useDebugConfig true

#define wsgDebug true

#define wsgSystemClockDebug false




#ifndef UWS_USE_SIMDUTF
  #define UWS_USE_SIMDUTF 1
#endif

#define SEND_BATCH_MESSAGE_SIZE  32


#define BATCH_ROUTE_MESSAGE true

#define ROUTE_MESSAGE_TO_ENCODE_FRAME_THREAD true

#endif
