"""Strict parser for opt-in QAS-07 events emitted by native RADV C paths.

The parser never synthesizes events. Queue duration is CPU-side RADV submit
latency. Resource IDs are process-local object-lifetime correlation tokens.
"""
from __future__ import annotations
import re
from typing import Iterable

_PATTERNS = (
    ("cache_lookup", re.compile(r'QAS07_CACHE.*pipeline_lookup result=(?P<result>hit|miss) type=(?P<type>\d+) internal=(?P<internal>\d+) app_cache=(?P<app>\d+)(?: key=(?P<key>[0-9a-f]{16}))?')),
    ("cache_insert", re.compile(r'QAS07_CACHE.*pipeline_insert type=(?P<type>\d+) shaders=(?P<shaders>\d+) inserted=(?P<inserted>\d+)(?: key=(?P<key>[0-9a-f]{16}))?')),
    ("shader_artifact_resolve", re.compile(r'QAS07_CACHE.*shader_artifact_resolve key=(?P<key>[0-9a-f]{16}) binary_bytes=(?P<binary_bytes>\d+) cache=native_radv')),
    ("memory_pressure", re.compile(r'QAS03_SAMPLE timestamp_ns=(?P<timestamp_ns>\d+) bytes_moved_total=(?P<bytes_moved>\d+) evictions_total=(?P<evictions>\d+) vram_usage_bytes=(?P<vram_usage>\d+) gtt_usage_bytes=(?P<gtt_usage>\d+) allocated_vram_bytes=(?P<allocated_vram>\d+) allocated_gtt_bytes=(?P<allocated_gtt>\d+)')),
    ("queue_begin", re.compile(r'QAS07_SCHED.*queue_submit_begin family=(?P<family>\d+) queue=(?P<queue>\d+) command_buffers=(?P<commands>\d+) waits=(?P<waits>\d+) signals=(?P<signals>\d+)')),
    ("queue_end", re.compile(r'QAS07_SCHED.*queue_submit_end family=(?P<family>\d+) queue=(?P<queue>\d+) result=(?P<result>-?\d+) cpu_submit_ns=(?P<duration>\d+)')),
    ("compile_admission_begin", re.compile(r'QAS07_SCHED.*compile_admission_begin active=(?P<active>\d+) limit=(?P<limit>\d+) peak=(?P<peak>\d+) waited=(?P<waited>\d+)(?: waiters=(?P<waiters>\d+))?')),
    ("compile_admission_end", re.compile(r'QAS07_SCHED.*compile_admission_end active=(?P<active>\d+) limit=(?P<limit>\d+) duration_ns=(?P<duration_ns>\d+)')),
    ("memory_alloc", re.compile(r'QAS07_RESOURCE.*memory_alloc_success size=(?P<size>\d+) bo_size=(?P<bo_size>\d+) type=(?P<type>\d+) heap=(?P<heap>\d+) internal=(?P<internal>\d+)(?: resource_id=(?P<resource_id>\d+))?')),
    ("memory_free", re.compile(r'QAS07_RESOURCE.*memory_free size=(?P<size>\d+) bo_size=(?P<bo_size>\d+) heap=(?P<heap>\d+)(?: resource_id=(?P<resource_id>\d+))?')),
    ("buffer_bind", re.compile(r'QAS07_RESOURCE.*buffer_bind offset=(?P<offset>\d+) range=(?P<range>\d+) bo_size=(?P<bo_size>\d+)(?: type=(?P<memory_type>\d+))? heap=(?P<heap>\d+)(?: buffer_id=(?P<buffer_id>\d+) memory_id=(?P<memory_id>\d+))?')),
    ("image_bind", re.compile(r'QAS07_RESOURCE.*image_bind plane=(?P<plane>\d+) offset=(?P<offset>\d+) range=(?P<range>\d+) bo_size=(?P<bo_size>\d+)(?: type=(?P<memory_type>\d+))? heap=(?P<heap>\d+) disjoint=(?P<disjoint>\d+)(?: image_id=(?P<image_id>\d+) memory_id=(?P<memory_id>\d+))?')),
    ("buffer_create", re.compile(r'QAS07_RESOURCE.*buffer_create size=(?P<size>\d+) usage=(?P<usage>\d+) flags=(?P<flags>\d+) sparse=(?P<sparse>\d+) has_bo=(?P<has_bo>\d+)(?: resource_id=(?P<resource_id>\d+))?')),
    ("buffer_destroy", re.compile(r'QAS07_RESOURCE.*buffer_destroy size=(?P<size>\d+) usage=(?P<usage>\d+) flags=(?P<flags>\d+)(?: resource_id=(?P<resource_id>\d+))?(?: memory_id=(?P<memory_id>\d+) offset=(?P<offset>\d+) range=(?P<range>\d+))?')),
    ("image_create", re.compile(r'QAS07_RESOURCE.*image_create width=(?P<width>\d+) height=(?P<height>\d+) depth=(?P<depth>\d+) format=(?P<format>\d+) usage=(?P<usage>\d+) flags=(?P<flags>\d+) mips=(?P<mips>\d+) layers=(?P<layers>\d+) samples=(?P<samples>\d+)(?: resource_id=(?P<resource_id>\d+))?')),
    ("image_destroy", re.compile(r'QAS07_RESOURCE.*image_destroy width=(?P<width>\d+) height=(?P<height>\d+) depth=(?P<depth>\d+) format=(?P<format>\d+) usage=(?P<usage>\d+) flags=(?P<flags>\d+) mips=(?P<mips>\d+) layers=(?P<layers>\d+)(?: resource_id=(?P<resource_id>\d+))?')),
    ("memory_map", re.compile(r'QAS07_RESOURCE.*memory_map_success offset=(?P<offset>\d+) size=(?P<size>\d+) heap=(?P<heap>\d+) flags=(?P<flags>\d+)(?: resource_id=(?P<resource_id>\d+))?')),
    ("memory_unmap", re.compile(r'QAS07_RESOURCE.*memory_unmap_success heap=(?P<heap>\d+) nested_map=(?P<nested>\d+)(?: resource_id=(?P<resource_id>\d+))?')),
)

def parse_qas07_events(lines: Iterable[str]) -> dict:
    events = []
    for line in lines:
        for kind, pattern in _PATTERNS:
            match = pattern.search(line)
            if match:
                fields = match.groupdict()
                for key, value in tuple(fields.items()):
                    if value is not None and value.lstrip("-").isdigit():
                        fields[key] = int(value)
                if kind.startswith("compile_admission_"):
                    scope = "RADV_Xclipse_shader_compile_admission"
                elif kind.startswith("cache_") or kind == "shader_artifact_resolve":
                    scope = "RADV_pipeline_cache"
                elif kind.startswith("queue_"):
                    scope = "RADV_queue_CPU_submit"
                elif kind == "memory_pressure":
                    scope = "RADV_AMDGPU_device_memory_counters"
                elif kind.endswith("_bind"):
                    scope = "RADV_Vulkan_resource_binding"
                elif kind.startswith("buffer_"):
                    scope = "RADV_Vulkan_buffer_lifecycle"
                elif kind.startswith("image_"):
                    scope = "RADV_Vulkan_image_lifecycle"
                elif kind.startswith("memory_map") or kind.startswith("memory_unmap"):
                    scope = "RADV_Vulkan_memory_mapping"
                else:
                    scope = "RADV_Vulkan_device_memory_lifecycle"
                events.append({"event": kind,
                               "source": "Mesa_RADV_QAS07" if kind != "memory_pressure" else "Mesa_RADV_QAS03_AMDGPU",
                               "quality": "measured_native_event", "scope": scope, "fields": fields})
                break
    return {"schema": "quasar.qas07.native_events", "version": 1, "events": events,
            "limitations": [
                "Queue duration measures CPU-side RADV submit envelope, not GPU execution time.",
                "Artifact persistence is controlled only through RADV's existing device-global vk_pipeline_cache skip_disk_cache policy; Mesa retains serialization, keying, validation and disk_cache ownership. QAS-02 JSON artifacts are not imported into native RADV binary objects.",
                "The Xclipse compile gate now applies a QAS-configurable concurrency cap to synchronous shader compilation. It does not provide semantic priority classes, dependency management, task cancellation, command submission scheduling, or physical GPU execution scheduling. Waiters recheck the cap after broadcast wakeups; FIFO fairness is not guaranteed.",
                "Resource bindings now retain memory identity, memory type, heap, offset and required range on the native RADV buffer/image objects. This is VkDeviceMemory suballocation-coordinate correlation for tracked regular bindings, not ownership of RADV/AMDGPU pooling, eviction, residency or migration policy.",
                "Resource IDs are monotonic process-local identifiers attached to RADV object lifetimes; they are not Vulkan handles and are not stable across process restarts.",
                "AMDGPU VRAM/GTT/bytes-moved/eviction counters are device-wide counters and are not attributable to one Vulkan process.",
                "No event is synthesized when native diagnostic output is absent.",
            ]}
