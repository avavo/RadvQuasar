/* SPDX-License-Identifier: MIT */
#ifndef QUASAR_NATIVE_PROTOCOL_H
#define QUASAR_NATIVE_PROTOCOL_H
#include "quasar_native_exporter.h"
/* JSONL protocol v1 is encoded by the exporter; this header fixes its version/size contract. */
#define QUASAR_NATIVE_PROTOCOL_MAX_MESSAGE QUASAR_NATIVE_EXPORT_LINE_MAX
#endif
