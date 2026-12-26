/* 调大 RTT 上行与 printf 缓冲，避免 CmBacktrace 诊断信息末尾被截断 */
#define BUFFER_SIZE_UP                  (2048)
#define SEGGER_RTT_PRINTF_BUFFER_SIZE   (256u)

#include "SEGGER_RTT_ConfDefaults.h"
