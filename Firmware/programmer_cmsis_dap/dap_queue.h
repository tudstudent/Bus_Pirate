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
 * @file dap_queue.h
 *
 * @brief CMSIS-DAP v2.1 atomic command support for the Free-DAP wrapper.
 *
 * Free-DAP implements neither 0x7E (DAP_QueueCommands) nor 0x7F
 * (DAP_ExecuteCommands).  This module adds both without editing the imported
 * dap.c/dap.h.  Request boundaries are derived from the CMSIS-DAP command
 * definitions, so each queued command is handed to dap_process_request() with
 * exactly its own bytes.
 *
 * DAP_QueueCommands packets are accumulated and acknowledged with
 * [0x7F, 0].  They execute when dap_core_process() next sees a non-queue
 * command; that call returns the queued [0x7F, count, responses...] block
 * before the new command's response.
 */

#ifndef BP_CMSIS_DAP_QUEUE_H
#define BP_CMSIS_DAP_QUEUE_H

#include <stdint.h>

/** Maximum number of commands held across queued packets. */
#define DAP_QUEUE_MAX_COMMANDS 32

/** Maximum raw request bytes held across queued packets. */
#define DAP_QUEUE_MAX_BYTES 256

/** Deepest DAP_ExecuteCommands nesting accepted inside an atomic block. */
#define DAP_QUEUE_MAX_DEPTH 2

/**
 * @brief Clears the pending command queue.
 */
void dap_queue_init(void);

/**
 * @brief Handles a DAP_QueueCommands (0x7E) request.
 *
 * A valid packet is appended and acknowledged with [0x7F, 0].  A malformed or
 * oversized packet is dropped without disturbing commands already queued.
 *
 * @return response length, or -1 when @p resp cannot hold the two-byte reply.
 */
int dap_queue_handle_queue(const uint8_t *req, int req_len, uint8_t *resp,
                           int resp_max);

/**
 * @brief Handles a DAP_ExecuteCommands (0x7F) request.
 *
 * @return response length, or -1 when the response cannot be assembled.
 */
int dap_queue_handle_execute(const uint8_t *req, int req_len, uint8_t *resp,
                             int resp_max);

/**
 * @brief Whether commands are waiting to execute.
 *
 * @return nonzero when the queue is non-empty.
 */
int dap_queue_pending(void);

/**
 * @brief Executes and clears every pending queued command.
 *
 * Writes [0x7F, count, responses...] to @p resp.
 *
 * @return response length, 0 when the queue was empty, or -1 on a response
 *         buffer failure.  The queue is cleared in every case.
 */
int dap_queue_flush(uint8_t *resp, int resp_max);

#endif /* !BP_CMSIS_DAP_QUEUE_H */
