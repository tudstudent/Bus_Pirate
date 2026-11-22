/**
 * @file cmsis_dap.h
 *
 * @brief CMSIS-DAP v2 personality - entry point and request framing.
 *
 * The USB transport is owned by usb_cmsis_dap.c.  This layer accumulates one
 * complete CMSIS-DAP request from bulk packets, hands it to the DAP core and
 * sends the complete response back through the same endpoint pair.
 */

#ifndef BP_CMSIS_DAP_H
#define BP_CMSIS_DAP_H

#include "base.h"

#ifdef BP_ENABLE_CMSIS_DAP_SUPPORT

#include "dap_core.h"

/**
 * Response buffer size.
 *
 * A request is limited to DAP_CORE_REQUEST_MAX (64 bytes), but a queued or
 * atomic command block can produce a much larger response.
 */
#define CMSIS_DAP_RESPONSE_SIZE 512

/**
 * @brief Initialise and run the CMSIS-DAP personality.
 *
 * This is the dedicated-probe entry point: it initialises the DAP core and
 * services USB bulk requests until the core cannot start.  A host USB reset or
 * deconfiguration is recovered by re-enumerating the same DAP identity.
 *
 * If the DAP core reports a start failure, the function releases the board and
 * restores the default CDC device before returning.
 */
void cmsis_dap_enter(void);

#endif /* BP_ENABLE_CMSIS_DAP_SUPPORT */

#endif /* BP_CMSIS_DAP_H */
