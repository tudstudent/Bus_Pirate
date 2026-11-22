/**
 * @file usb_cmsis_dap.c
 *
 * @brief CMSIS-DAP v2 personality - USB bulk transport.
 *
 * Vendor-class CMSIS-DAP v2 interface (VID/PID 04D8:FB01) with one bulk OUT
 * and one bulk IN endpoint on endpoint 2, 64-byte packets.  The re-enumeration
 * and endpoint 2 handling follow the AVRISP-MKII personality.
 *
 * Nothing in this file is hardware-validated: it only defines the transport
 * contract and reuses the proven core USB stack entry points.
 */

#include "base.h"
#include "usb_cmsis_dap.h"

#ifdef BP_ENABLE_CMSIS_DAP_SUPPORT

/* The CDC descriptor arrays are defined in descriptors.h, which is included
   by main.c.  Declaring them here avoids a second definition. */
extern ROMPTR const unsigned char cdc_device_descriptor[];
extern ROMPTR const unsigned char cdc_config_descriptor[];
extern ROMPTR const unsigned char cdc_str_descs[];
#define CMSIS_DAP_CDC_NUM_STRINGS 4u

/** Detach time for a USB re-enumeration, in milliseconds. */
#define CMSIS_DAP_USB_DETACH_MS 100

/** Bounded attach wait while the host may hold the bus in reset. */
#define CMSIS_DAP_USB_ATTACH_TIMEOUT_US 2000000UL

/** Bounded wait for the host to configure the restored CDC device. */
#define CMSIS_DAP_USB_BIND_TIMEOUT_US 120000000UL

/** Bounded wait for the host to read one IN packet. */
#define CMSIS_DAP_USB_IN_TIMEOUT_US 5000000UL

/* Device descriptor: vendor class at the interface, VID/PID 04D8:FB01. */
static ROMPTR const unsigned char cmsis_dap_device_descriptor[] = {
    0x12,                        /* bLength */
    1u,                          /* bDescriptorType (Device) */
    0x00, 0x02,                  /* bcdUSB 2.00 */
    0x00,                        /* bDeviceClass (defined per interface) */
    0x00,                        /* bDeviceSubClass */
    0x00,                        /* bDeviceProtocol */
    USB_EP0_BUFFER_SIZE,         /* bMaxPacketSize0 */
    LOWB(USB_CMSIS_DAP_VID),     /* idVendor */
    HIGHB(USB_CMSIS_DAP_VID),
    LOWB(USB_CMSIS_DAP_PID),     /* idProduct */
    HIGHB(USB_CMSIS_DAP_PID),
    LOWB(USB_DEV),               /* bcdDevice */
    HIGHB(USB_DEV),
    1u,                          /* iManufacturer */
    2u,                          /* iProduct */
    3u,                          /* iSerialNumber */
    1u                           /* bNumConfigurations */
};

/* Configuration: one vendor interface, bulk EP2 OUT + EP2 IN, 64 bytes. */
static ROMPTR const unsigned char cmsis_dap_config_descriptor[] = {
    0x09,                        /* bLength */
    2u,                          /* bDescriptorType (Configuration) */
    0x20, 0x00,                  /* wTotalLength (32) */
    1u,                          /* bNumInterfaces */
    1u,                          /* bConfigurationValue */
    0u,                          /* iConfiguration */
    0x80,                        /* bmAttributes (bus powered) */
    0x32,                        /* bMaxPower (100 mA) */

    0x09,                        /* bLength */
    4u,                          /* bDescriptorType (Interface) */
    0u,                          /* bInterfaceNumber */
    0u,                          /* bAlternateSetting */
    2u,                          /* bNumEndpoints */
    0xFF,                        /* bInterfaceClass (vendor specific) */
    0x00,                        /* bInterfaceSubClass */
    0x00,                        /* bInterfaceProtocol */
    0u,                          /* iInterface */

    0x07,                        /* bLength */
    5u,                          /* bDescriptorType (Endpoint) */
    0x02,                        /* bEndpointAddress (OUT 2) */
    0x02,                        /* bmAttributes (bulk) */
    LOWB(USB_CMSIS_DAP_PACKET_SIZE),
    HIGHB(USB_CMSIS_DAP_PACKET_SIZE),
    0x00,                        /* bInterval */

    0x07,                        /* bLength */
    5u,                          /* bDescriptorType (Endpoint) */
    0x82,                        /* bEndpointAddress (IN 2) */
    0x02,                        /* bmAttributes (bulk) */
    LOWB(USB_CMSIS_DAP_PACKET_SIZE),
    HIGHB(USB_CMSIS_DAP_PACKET_SIZE),
    0x00                         /* bInterval */
};

/* String descriptors (index 0 is the language). */
static ROMPTR const unsigned char cmsis_dap_string_descriptors[] = {
    4, 3u, 0x09, 0x04,
    42, 3u, 'D', 0, 'a', 0, 'n', 0, 'g', 0, 'e', 0, 'r', 0, 'o', 0, 'u', 0,
           's', 0, ' ', 0, 'P', 0, 'r', 0, 'o', 0, 't', 0, 'o', 0, 't', 0,
           'y', 0, 'p', 0, 'e', 0, 's', 0,
    48, 3u, 'B', 0, 'u', 0, 's', 0, ' ', 0, 'P', 0, 'i', 0, 'r', 0, 'a', 0,
           't', 0, 'e', 0, ' ', 0, 'v', 0, '4', 0, ' ', 0, 'C', 0, 'M', 0,
           'S', 0, 'I', 0, 'S', 0, '-', 0, 'D', 0, 'A', 0, 'P', 0,
    18, 3u, '0', 0, '0', 0, '0', 0, '0', 0, '0', 0, '0', 0, '0', 0, '1', 0
};

#define CMSIS_DAP_NUM_STRINGS 4

static uint8_t cmsis_dap_usb_out_buffer[USB_CMSIS_DAP_PACKET_SIZE];
static uint8_t cmsis_dap_usb_in_buffer[USB_CMSIS_DAP_PACKET_SIZE];
static volatile BDentry *volatile cmsis_dap_ep_out;
static volatile BDentry *volatile cmsis_dap_ep_in;
static bool cmsis_dap_ep_out_owned;
static uint16_t cmsis_dap_ep_out_length;

/** True while the CMSIS-DAP personality is enumerated. */
volatile bool cmsis_dap_usb_personality_active;

extern volatile uint8_t usb_device_state;

void usb_cmsis_dap_initialize(void) {
  cmsis_dap_usb_personality_active = true;
  cmsis_dap_ep_out = NULL;
  cmsis_dap_ep_in = NULL;
  usb_init(cmsis_dap_device_descriptor, cmsis_dap_config_descriptor,
           cmsis_dap_string_descriptors, CMSIS_DAP_NUM_STRINGS);
}

void usb_cmsis_dap_configure_endpoints(void) {
  usb_unset_in_handler(1);
  usb_unset_out_handler(1);
  usb_unset_in_handler(2);
  usb_unset_out_handler(2);

  USB_UEP1 = 0;
  USB_UEP2 = USB_EP_INOUT;

  cmsis_dap_ep_out = &usb_bdt[USB_CALC_BD(2, USB_DIR_OUT, USB_PP_EVEN)];
  cmsis_dap_ep_in = &usb_bdt[USB_CALC_BD(2, USB_DIR_IN, USB_PP_EVEN)];

  cmsis_dap_ep_out->BDADDR = cmsis_dap_usb_out_buffer;
  cmsis_dap_ep_out->BDCNT = USB_CMSIS_DAP_PACKET_SIZE;
  cmsis_dap_ep_out->BDSTAT = UOWN + DTSEN;

  cmsis_dap_ep_in->BDADDR = cmsis_dap_usb_in_buffer;
  cmsis_dap_ep_in->BDCNT = 0;
  cmsis_dap_ep_in->BDSTAT = DTS + DTSEN;

  cmsis_dap_ep_out_owned = false;
  cmsis_dap_ep_out_length = 0;
}

/** Re-arms the OUT endpoint, dropping any bytes left in the buffer. */
static void usb_cmsis_dap_release_packet(void) {
  if (!cmsis_dap_ep_out_owned) {
    return;
  }

  cmsis_dap_ep_out->BDCNT = USB_CMSIS_DAP_PACKET_SIZE;
  cmsis_dap_ep_out->BDSTAT =
      ((cmsis_dap_ep_out->BDSTAT ^ DTS) & DTS) | (UOWN + DTSEN);

  cmsis_dap_ep_out_owned = false;
  cmsis_dap_ep_out_length = 0;
}

/** Waits for the next OUT packet while the link stays configured. */
static bool usb_cmsis_dap_wait_packet(void) {
  if (usb_device_state < CONFIGURED_STATE) {
    return false;
  }
  while (cmsis_dap_ep_out->BDSTAT & UOWN) {
    if (usb_device_state < CONFIGURED_STATE) {
      return false;
    }
  }

  if (usb_device_state < CONFIGURED_STATE) {
    return false;
  }

  cmsis_dap_ep_out_owned = true;
  cmsis_dap_ep_out_length = cmsis_dap_ep_out->BDCNT;
  return true;
}

/** Waits for the IN endpoint, bounded so a lost host cannot wedge mode. */
static bool usb_cmsis_dap_wait_in(void) {
  uint32_t start = bp_timer_microseconds();

  while (cmsis_dap_ep_in->BDSTAT & UOWN) {
    if (usb_device_state < CONFIGURED_STATE) {
      return false;
    }
    if ((uint32_t)(bp_timer_microseconds() - start) >=
        CMSIS_DAP_USB_IN_TIMEOUT_US) {
      return false;
    }
  }
  return usb_device_state >= CONFIGURED_STATE;
}

static bool usb_cmsis_dap_send_packet(const uint8_t *buffer,
                                     const uint16_t length) {
  if (!usb_cmsis_dap_wait_in()) {
    return false;
  }

  /* The SIE owns both the descriptor and its buffer until UOWN clears. */
  memcpy(cmsis_dap_usb_in_buffer, buffer, length);

  cmsis_dap_ep_in->BDCNT = length;
  cmsis_dap_ep_in->BDSTAT =
      ((cmsis_dap_ep_in->BDSTAT ^ DTS) & DTS) | (UOWN + DTSEN);
  return true;
}

bool usb_cmsis_dap_send_response(const uint8_t *buffer, uint16_t length) {
  uint16_t position = 0;

  while ((length - position) >= USB_CMSIS_DAP_PACKET_SIZE) {
    if (!usb_cmsis_dap_send_packet(&buffer[position],
                                   USB_CMSIS_DAP_PACKET_SIZE)) {
      return false;
    }
    position += USB_CMSIS_DAP_PACKET_SIZE;
  }

  if (length > position) {
    if (!usb_cmsis_dap_send_packet(&buffer[position], length - position)) {
      return false;
    }
  }

  /* Terminate transfers that are an exact packet multiple with a ZLP. */
  if (length && ((length % USB_CMSIS_DAP_PACKET_SIZE) == 0)) {
    if (!usb_cmsis_dap_send_packet(&buffer[position], 0)) {
      return false;
    }
  }

  return true;
}

usb_cmsis_dap_read_result_t usb_cmsis_dap_read_request(
    uint8_t *buffer, uint16_t capacity, uint16_t *length) {
  uint16_t total = 0;
  bool oversize = false;

  *length = 0;
  for (;;) {
    uint16_t packet_length;

    if (!usb_cmsis_dap_wait_packet()) {
      return USB_CMSIS_DAP_READ_LINK_LOST;
    }

    packet_length = cmsis_dap_ep_out_length;
    if (packet_length > USB_CMSIS_DAP_PACKET_SIZE) {
      oversize = true;
    } else if (!oversize && packet_length <= (uint16_t)(capacity - total)) {
      memcpy(&buffer[total], cmsis_dap_usb_out_buffer, packet_length);
      total += packet_length;
    } else if (packet_length != 0) {
      oversize = true;
    }

    usb_cmsis_dap_release_packet();

    if (packet_length < USB_CMSIS_DAP_PACKET_SIZE) {
      if (oversize) {
        return USB_CMSIS_DAP_READ_OVERSIZE;
      }
      *length = total;
      return USB_CMSIS_DAP_READ_OK;
    }
  }
}

static void usb_cmsis_dap_detach(void) {
  DisableGlobalUsbInterrupt();
  U1CONbits.USBEN = 0;
  bp_delay_ms(CMSIS_DAP_USB_DETACH_MS);
}

/* usb_start() has an unbounded SE0 wait.  Keep USB IRQs masked until the
   line leaves reset, but bound a host-held reset with the delay timer. */
static bool usb_cmsis_dap_attach(void) {
  uint32_t start;

  EnableUsb();
  usb_device_state = ATTACHED_STATE;
  start = bp_timer_microseconds();
  while (SingleEndedZeroIsSet()) {
    if ((uint32_t)(bp_timer_microseconds() - start) >=
        CMSIS_DAP_USB_ATTACH_TIMEOUT_US) {
      return false;
    }
  }
  usb_device_state = DEFAULT_STATE;
  EnableUsbGlobalInterrupt();
  return true;
}

bool usb_cmsis_dap_restart(void) {
  usb_cmsis_dap_detach();
  cmsis_dap_usb_personality_active = true;
  cmsis_dap_ep_out = NULL;
  cmsis_dap_ep_in = NULL;
  usb_init(cmsis_dap_device_descriptor, cmsis_dap_config_descriptor,
           cmsis_dap_string_descriptors, CMSIS_DAP_NUM_STRINGS);
  return usb_cmsis_dap_attach();
}

void usb_cmsis_dap_restore_cdc(void) {
  for (;;) {
    uint32_t start;

    usb_cmsis_dap_detach();
    cmsis_dap_usb_personality_active = false;
    cmsis_dap_ep_out = NULL;
    cmsis_dap_ep_in = NULL;
    usb_init(cdc_device_descriptor, cdc_config_descriptor, cdc_str_descs,
             CMSIS_DAP_CDC_NUM_STRINGS);
    initCDC();
    if (!usb_cmsis_dap_attach()) {
      continue;
    }

    /* A slow or restarted host gets a fresh detach/attach, not a wait
       that never ends. */
    start = bp_timer_microseconds();
    while (usb_device_state < CONFIGURED_STATE) {
      if ((uint32_t)(bp_timer_microseconds() - start) >=
          CMSIS_DAP_USB_BIND_TIMEOUT_US) {
        break;
      }
      bp_delay_ms(1);
    }
    if (usb_device_state >= CONFIGURED_STATE) {
      return;
    }
  }
}

#endif /* BP_ENABLE_CMSIS_DAP_SUPPORT */
