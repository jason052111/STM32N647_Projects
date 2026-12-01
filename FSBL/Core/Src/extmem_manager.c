#include "extmem_manager.h"
#include <string.h>

void MX_EXTMEM_MANAGER_Init(void)
{
  memset(extmem_list_config, 0, sizeof(extmem_list_config));
  extmem_list_config[EXTMEMORY_1].MemType = EXTMEM_USER;
  (void)EXTMEM_Init(EXTMEMORY_1, 0U);
}
