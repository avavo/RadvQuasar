# QUASAR Native Integration Layer (QNIL)

QNIL is a per-device C11 layer with a bounded event ring and native module controls. RADV hooks emit observations to QNIL; the event exporter and IPC worker run on a dedicated thread and keep socket operations out of Vulkan/RADV hot paths.

When `QUASAR_NATIVE_IPC_SOCKET` is configured and QNIL is enabled, `radv_CreateDevice` starts the event IPC worker. When `QUASAR_NATIVE_POLICY_SOCKET` is also configured, RADV starts a separate native policy endpoint using the same QNIL session/device identity. Teardown stops the policy endpoint and IPC worker before finalizing QNIL.

The native policy endpoint accepts bounded version-1 length-prefixed JSON commands over AF_UNIX `SOCK_STREAM`. It authenticates the peer UID with `SO_PEERCRED`, validates session/device identity, policy ID, value, generation and reversibility, and invokes only `quasar_native_set_module_enabled()`. Supported IDs are `QNIL_MODULE_ARTIFACT`, `QNIL_MODULE_SCHEDULER`, `QNIL_MODULE_RESOURCE`, and `QNIL_MODULE_CONTROLLER`; each changes only the corresponding QNIL observation/controller module bit for this device. The endpoint independently reads `active_modules` before acknowledging and supports a separate `policy_query` read-back.

These controls do **not** change RADV shader compilation limits, physical GPU scheduling, memory residency, cache persistence, `vk_pipeline_cache`, or Mesa disk-cache behavior. Those policies remain unsupported because no safe owner-backed runtime setter was found. QNIL module activation is runtime telemetry/configuration control, not a claim of GPU performance optimization.

The event exporter retains one failed serialized event for retry after reconnect. The QNIL ring remains bounded; overflow is counted. Event transport still has no receiver ACK or durable spool, so a connection that accepts a send and then loses the event before processing can still lose telemetry. Policy requests have their own request/ACK correlation and do not share the event wire format.

No Python is embedded in RADV, no JSON cache import is introduced, and no physical GPU scheduling or destructive memory/cache operation is implemented.

The integration still has **No QAS-02 JSON import** into RADV native pipeline objects and **does not add priority queues** or claim task-priority control.


RADV per-device socket naming (Round14): `QUASAR_NATIVE_IPC_SOCKET` and `QUASAR_NATIVE_POLICY_SOCKET` may contain one literal `%d` token. RADV replaces it with the 16-digit lowercase hexadecimal QNIL device ID derived from the physical device UUID. The external receiver/service must use the same expanded path and device ID. Without `%d`, the path is shared and is only suitable for a single device endpoint.
