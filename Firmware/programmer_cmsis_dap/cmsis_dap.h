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

/**
 * Maximum CMSIS-DAP command or response size held by the personality.
 *
 * This must be at least the DAP_Info packet size advertised by the DAP core.
 */
#define CMSIS_DAP_BUFFER_SIZE 512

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

/*
 * DAP core interface.  The implementation is part of the DAP core port
 * (dap_core.c, on the core branch); this personality only supplies the USB
 * framing.
 *
 * dap_core_init() returns 0 on success.
 * dap_core_process() returns the response length in bytes, or a negative
 * value on a malformed request.
 */
int dap_core_init(void);
int dap_core_process(const uint8_t *req, int req_len, uint8_t *resp,
                     int resp_max);

#endif /* BP_ENABLE_CMSIS_DAP_SUPPORT */

#endif /* BP_CMSIS_DAP_H */
