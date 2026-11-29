#pragma once

//
// Generic headers.
//

#include "dpm.h"
#include "idriver.h"
#include "pe.h"
#include "port.h"
#include "pd_log.h"
#include "prl.h"
#include "task.h"
#include "tc.h"

//
// Built-in drivers, if enabled by user.
//

#ifdef PD_USE_EXT_TCPC_FUSB302
#include "drivers/ext_tcpc/fusb302.h"
#endif // PD_USE_EXT_TCPC_FUSB302

#ifdef PD_USE_EXT_TCPC_HAL_ESPIDF
#include "drivers/ext_tcpc/hal_espidf.h"
#endif // PD_USE_EXT_TCPC_HAL_ESPIDF
