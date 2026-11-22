/**
 * @file cmsis_dap.c
 *
 * @brief CMSIS-DAP v2 personality - entry point and request framing.
 *
 * One bulk OUT packet is one complete request (up to 64 bytes).  The request is
 * passed to the DAP core and one response packet of up to 64 bytes is sent
 * back; no ZLP terminator is used.
 *
 * CMSIS-DAP v2 is an opt-in v4 build; the default CDC image does not include
 * this file.
 */

#include "base.h"
#include "cmsis_dap.h"
#include "usb_cmsis_dap.h"

#ifdef BP_ENABLE_CMSIS_DAP_SUPPORT

/** CMSIS-DAP response for an invalid, oversized or unstartable command. */
#define CMSIS_DAP_RESPONSE_ERROR 0xFF

/** Grace period for the host to reconfigure after a bus reset. */
#define CMSIS_DAP_RECONFIG_TIMEOUT_US 2000000UL

/** Driver-binding budget after a deliberate re-enumeration. */
#define CMSIS_DAP_BIND_TIMEOUT_US 120000000UL

static uint8_t cmsis_dap_request_buffer[DAP_CORE_REQUEST_MAX];
static uint8_t cmsis_dap_response_buffer[CMSIS_DAP_RESPONSE_SIZE];

/** Waits, bounded, for the host to configure the device. */
static bool cmsis_dap_wait_configured(uint32_t timeout_us) {
  uint32_t start = bp_timer_microseconds();

  while (usb_device_state < CONFIGURED_STATE) {
    if ((uint32_t)(bp_timer_microseconds() - start) >= timeout_us) {
      return false;
    }
    bp_delay_ms(1);
  }
  return true;
}

void cmsis_dap_enter(void) {
  if (dap_core_init() != 0) {
    /* Leave the target released and give the host a usable CDC device. */
    bp_reset_board_state();
    usb_cmsis_dap_restore_cdc();
    return;
  }

  for (;;) {
    usb_cmsis_dap_read_result_t result;
    uint16_t request_length;
    int response_length;

    if (usb_device_state < CONFIGURED_STATE) {
      /* A bus reset or deconfiguration usually reconfigures by itself.
         Reload the DAP descriptors only when the host does not return. */
      if (cmsis_dap_wait_configured(CMSIS_DAP_RECONFIG_TIMEOUT_US)) {
        continue;
      }
      while (!usb_cmsis_dap_restart()) {
        bp_delay_ms(100);
      }
      (void)cmsis_dap_wait_configured(CMSIS_DAP_BIND_TIMEOUT_US);
      continue;
    }

    result = usb_cmsis_dap_read_request(cmsis_dap_request_buffer,
                                        sizeof(cmsis_dap_request_buffer),
                                        &request_length);
    if (result == USB_CMSIS_DAP_READ_LINK_LOST) {
      continue;
    }

    if (result == USB_CMSIS_DAP_READ_OVERSIZE || request_length == 0) {
      /* A ZLP is not a request; an oversized packet gets the invalid-command
         reply. */
      if (result == USB_CMSIS_DAP_READ_OK) {
        continue;
      }
      cmsis_dap_response_buffer[0] = CMSIS_DAP_RESPONSE_ERROR;
      response_length = 1;
    } else {
      response_length = dap_core_process(
          cmsis_dap_request_buffer, (int)request_length,
          cmsis_dap_response_buffer, (int)sizeof(cmsis_dap_response_buffer));
      if (response_length < 0 ||
          response_length > (int)sizeof(cmsis_dap_response_buffer)) {
        cmsis_dap_response_buffer[0] = CMSIS_DAP_RESPONSE_ERROR;
        response_length = 1;
      } else if (response_length == 0) {
        /* DAP_TransferAbort has no response; send nothing. */
        continue;
      }
    }

    if (!usb_cmsis_dap_send_response(cmsis_dap_response_buffer,
                                     (uint16_t)response_length)) {
      /* Drop the stale IN packet and re-enumerate instead of letting the next
         response arrive out of order. */
      while (!usb_cmsis_dap_restart()) {
        bp_delay_ms(100);
      }
    }
  }
}

#endif /* BP_ENABLE_CMSIS_DAP_SUPPORT */
