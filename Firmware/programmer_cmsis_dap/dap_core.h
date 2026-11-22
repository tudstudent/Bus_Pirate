/*
 * This file is part of the Bus Pirate project
 * (http://code.google.com/p/the-bus-pirate/).
 *
 * To the extent possible under law, the Bus Pirate project has waived all
 * copyright and related or neighboring rights to Bus Pirate.  This work is
 * published from United States.
 *
 * For details see: http://creativecommons.org/publicdomain/zero/1.0/.
 */

/**
 * @file dap_core.h
 *
 * @brief Thin transport-independent wrapper around the imported Free-DAP core.
 *
 * The USB bulk personality owns framing and calls dap_core_process() once for
 * each CMSIS-DAP request.  Queued commands (DAP_QueueCommands, 0x7E) are held
 * in dap_queue.c and execute when the next non-queue request arrives, before
 * that request is processed.  DAP_ExecuteCommands (0x7F) executes its commands
 * atomically within the same call.
 */

#ifndef BP_CMSIS_DAP_CORE_H
#define BP_CMSIS_DAP_CORE_H

#include <stdint.h>

/** Maximum request packet accepted by the wrapper (DAP_CONFIG_PACKET_SIZE). */
#define DAP_CORE_REQUEST_MAX 64

/**
 * @brief Initialises the Free-DAP state and clears the command queue.
 *
 * @return 0 on success.
 */
int dap_core_init(void);

/**
 * @brief Processes one CMSIS-DAP request packet.
 *
 * @param[in] req the request bytes, starting with the command ID.
 * @param[in] req_len number of request bytes (1..DAP_CORE_REQUEST_MAX).
 * @param[out] resp buffer for the response bytes.
 * @param[in] resp_max capacity of @p resp in bytes.
 *
 * @return number of response bytes, 0 when the command has no response
 *         (DAP_TransferAbort, 0x07), or -1 on invalid arguments or a response
 *         that cannot be assembled.
 *
 * A DAP_QueueCommands packet is acknowledged with the CMSIS-DAP v2.1
 * [0x7F, 0] response.  When a later non-queue request is processed, the queued
 * responses are returned first as a [0x7F, count, responses...] block followed
 * by the response to that request.  DAP_ExecuteCommands returns its own
 * [0x7F, count, responses...] block.  The caller must provide a response
 * buffer large enough for the queued block plus the final response.
 */
int dap_core_process(const uint8_t *req, int req_len, uint8_t *resp,
                     int resp_max);

#endif /* !BP_CMSIS_DAP_CORE_H */
