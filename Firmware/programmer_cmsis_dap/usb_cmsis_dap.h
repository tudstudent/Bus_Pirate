/* SPDX-License-Identifier: Apache-2.0 */

/**
 * @file usb_cmsis_dap.h
 *
 * @brief CMSIS-DAP v2 personality - USB bulk transport.
 *
 * The CMSIS-DAP v2 host protocol runs over a vendor-class interface with one
 * bulk OUT and one bulk IN endpoint on endpoint 2.  This module owns the
 * descriptors, the CDC-to-DAP re-enumeration and the endpoint 2 packet path;
 * the command framing lives in cmsis_dap.c.
 */

#ifndef BP_USB_CMSIS_DAP_H
#define BP_USB_CMSIS_DAP_H

#include "base.h"

#ifdef BP_ENABLE_CMSIS_DAP_SUPPORT

/** USB bulk packet size for both endpoint 2 directions. */
#define USB_CMSIS_DAP_PACKET_SIZE 64

/** Vendor ID: the Bus Pirate's registered Dangerous Prototypes VID. */
#define USB_CMSIS_DAP_VID 0x04D8

/** Product ID: dedicated CMSIS-DAP v2 bulk personality. */
#define USB_CMSIS_DAP_PID 0xFB01

/** Result of one complete request transfer. */
typedef enum {
  USB_CMSIS_DAP_READ_OK = 0,
  USB_CMSIS_DAP_READ_LINK_LOST,
  USB_CMSIS_DAP_READ_OVERSIZE
} usb_cmsis_dap_read_result_t;

/** True while the CMSIS-DAP personality owns endpoint 2. */
extern volatile bool cmsis_dap_usb_personality_active;

/**
 * @brief Detach CDC, load the CMSIS-DAP descriptors and attach.
 *
 * Called from cmsis_dap_enter() after the BBIO1 entry byte 0x0A.  The matching
 * usb_cmsis_dap_restore_cdc() returns the device to the normal CDC image.
 *
 * @return true when the bus left the SE0 reset state.
 */
bool usb_cmsis_dap_switch_to_dap(void);

/** Arm the bulk endpoint 2 pair (called from user_configured_init()). */
void usb_cmsis_dap_configure_endpoints(void);

/**
 * @brief Restore the default CDC descriptors and wait for configuration.
 *
 * This is the recovery path when the DAP core cannot start.  It follows the
 * AVRISP-MKII detach/attach sequence and retries until the host configures the
 * CDC device again.
 */
void usb_cmsis_dap_restore_cdc(void);

/**
 * @brief Whether a complete OUT packet is waiting.
 *
 * Non-blocking poll for the personality loop.  When true, call
 * usb_cmsis_dap_read_request() once to consume the packet.
 */
bool usb_cmsis_dap_request_pending(void);

/**
 * @brief Wait for the host to read the last queued response.
 *
 * Used before the vendor-exit personality teardown so the [0x80, 0x00] reply
 * is delivered before the IN endpoint disappears.  Bounded by the IN timeout.
 *
 * @return true when the endpoint was released by the host.
 */
bool usb_cmsis_dap_flush_response(void);

/**
 * @brief Receive one complete request.
 *
 * One bulk OUT packet is one complete CMSIS-DAP request: a full 64-byte packet
 * is not continued.  A zero-length packet is returned with @p length set to
 * zero and is ignored by the caller.  Call usb_cmsis_dap_request_pending()
 * first; with no packet pending this returns USB_CMSIS_DAP_READ_LINK_LOST.
 *
 * @param[out] buffer destination for up to @p capacity request bytes.
 * @param[in] capacity destination size in bytes.
 * @param[out] length number of valid bytes in @p buffer.
 *
 * @return transfer result.
 */
usb_cmsis_dap_read_result_t usb_cmsis_dap_read_request(
    uint8_t *buffer, uint16_t capacity, uint16_t *length);

/**
 * @brief Send one complete response.
 *
 * The response must fit in one 64-byte packet; it is sent as one transfer with
 * no ZLP.  The DAP packet size is 64.
 *
 * @param[in] buffer response bytes.
 * @param[in] length number of response bytes.
 *
 * @return true when the response was queued; false for an oversized response
 *         or link loss.
 */
bool usb_cmsis_dap_send_response(const uint8_t *buffer, uint16_t length);

#endif /* BP_ENABLE_CMSIS_DAP_SUPPORT */

#endif /* BP_USB_CMSIS_DAP_H */
