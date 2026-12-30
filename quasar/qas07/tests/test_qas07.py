from pathlib import Path
from quasar.qas07 import parse_qas07_events

ROOT = Path(__file__).resolve().parents[3]

def test_parser_accepts_native_events_and_keeps_scopes_distinct():
    parsed = parse_qas07_events([
        "QAS07_CACHE pipeline_lookup result=hit type=0 internal=0 app_cache=1",
        "QAS07_CACHE pipeline_insert type=1 shaders=2 inserted=1 key=0123456789abcdef",
        "QAS07_CACHE shader_artifact_resolve key=0123456789abcdef binary_bytes=4096 cache=native_radv",
        "QUASAR_MEM: QAS03_SAMPLE timestamp_ns=1000 bytes_moved_total=2000 evictions_total=3 vram_usage_bytes=4000 gtt_usage_bytes=5000 allocated_vram_bytes=6000 allocated_gtt_bytes=7000",
        "QAS07_SCHED queue_submit_begin family=0 queue=1 command_buffers=2 waits=1 signals=1",
        "QAS07_SCHED queue_submit_end family=0 queue=1 result=0 cpu_submit_ns=2500",
        "QAS07_RESOURCE memory_alloc_success size=4096 bo_size=4096 type=0 heap=0 internal=0",
        "QAS07_RESOURCE memory_free size=4096 bo_size=4096 heap=0",
        "QAS07_RESOURCE buffer_bind offset=256 range=4096 bo_size=8192 heap=1",
        "QAS07_RESOURCE image_bind plane=0 offset=0 range=16384 bo_size=32768 heap=0 disjoint=0",
        "QAS07_RESOURCE buffer_create size=4096 usage=128 flags=0 sparse=0 has_bo=0",
        "QAS07_RESOURCE buffer_destroy size=4096 usage=128 flags=0",
        "QAS07_RESOURCE image_create width=1920 height=1080 depth=1 format=37 usage=16 flags=0 mips=1 layers=1 samples=1",
        "QAS07_RESOURCE image_destroy width=1920 height=1080 depth=1 format=37 usage=16 flags=0 mips=1 layers=1",
        "QAS07_RESOURCE memory_map_success offset=0 size=4096 heap=1 flags=0",
        "QAS07_RESOURCE memory_unmap_success heap=1 nested_map=0",
    ])
    assert len(parsed["events"]) == 16
    assert parsed["events"][2]["event"] == "shader_artifact_resolve"
    assert parsed["events"][2]["fields"]["binary_bytes"] == 4096
    assert parsed["events"][3]["scope"] == "RADV_AMDGPU_device_memory_counters"
    assert parsed["events"][5]["fields"]["duration"] == 2500
    assert parsed["events"][8]["scope"] == "RADV_Vulkan_resource_binding"
    assert parsed["events"][9]["fields"]["range"] == 16384
    assert parsed["events"][10]["scope"] == "RADV_Vulkan_buffer_lifecycle"
    assert parsed["events"][12]["scope"] == "RADV_Vulkan_image_lifecycle"
    assert parsed["events"][14]["scope"] == "RADV_Vulkan_memory_mapping"
    assert "not GPU execution time" in parsed["limitations"][0]

def test_parser_does_not_fabricate_missing_events():
    assert parse_qas07_events(["ordinary RADV log"]) ["events"] == []

def test_native_instrumentation_is_in_real_radv_files():
    mesa = ROOT / "mesa/src/amd/vulkan"
    checks = {
        "radv_pipeline_cache.c": ("QAS07_CACHE", "vk_pipeline_cache_lookup_object", "vk_pipeline_cache_add_object", "shader_artifact_resolve", "pipeline->blake3[0]"),
        "radv_queue.c": ("QAS07_SCHED", "radv_queue_submit_normal", "radv_queue_submit_bind_sparse_memory"),
        "radv_device_memory.c": ("QAS07_RESOURCE", "radv_alloc_memory", "radv_free_memory"),
        "radv_buffer.c": ("QAS07_RESOURCE", "radv_BindBufferMemory2", "buffer_bind", "buffer_create", "buffer_destroy"),
        "radv_image.c": ("QAS07_RESOURCE", "radv_BindImageMemory2", "image_bind", "image_create", "image_destroy"),
        "radv_device_memory.c": ("memory_alloc_success", "memory_free", "memory_map_success", "memory_unmap_success"),
    }
    for name, needles in checks.items():
        source = (mesa / name).read_text()
        assert all(needle in source for needle in needles), name


def test_native_runtime_sources_are_linked_into_libradv():
    meson = (ROOT / "mesa/src/amd/vulkan/meson.build").read_text()
    runtime = (ROOT / "mesa/src/vulkan/runtime/meson.build").read_text()
    assert "src/quasar_diagnostics.c" in runtime
    assert "native/quasar_native.c" in meson
    assert "src/quasar_options.c" in meson


def test_resource_lifecycle_hooks_are_after_successful_native_operations():
    mesa = ROOT / "mesa/src/amd/vulkan"
    buffer = (mesa / "radv_buffer.c").read_text()
    image = (mesa / "radv_image.c").read_text()
    memory = (mesa / "radv_device_memory.c").read_text()

    # Buffer creation emits only after the allocation path returned success;
    # destruction emits only after a valid public handle was resolved.
    assert buffer.index("*pBuffer = radv_buffer_to_handle(buffer);") < buffer.index('"buffer_create size=')
    assert buffer.index('if (!buffer)\n      return;') < buffer.index('"buffer_destroy size=')

    # Image creation's QAS event follows all fallible post-create setup.
    image_create = image[image.index("radv_CreateImage("):image.index("radv_DestroyImage(")]
    assert image_create.index("radv_image_create_sparse_bo") < image_create.index('"image_create width=')
    assert image_create.index('if (result != VK_SUCCESS)') < image_create.index('"image_create width=')

    # Map success is emitted only after a non-NULL mapping; unmap success is
    # emitted after the winsys unmap failure branch.
    map_fn = memory[memory.index("radv_MapMemory2("):memory.index("radv_UnmapMemory2(")]
    unmap_fn = memory[memory.index("radv_UnmapMemory2("):memory.index("radv_FlushMappedMemoryRanges(")]
    assert map_fn.index("if (*ppData)") < map_fn.index('"memory_map_success')
    assert unmap_fn.rindex("buffer_unmap") < unmap_fn.rindex('"memory_unmap_success')


def test_artifact_observation_is_on_native_shader_cache_resolution_path():
    source = (ROOT / "mesa/src/amd/vulkan/radv_pipeline_cache.c").read_text()
    shader_create = source[source.index("radv_shader_create("):source.index("const struct vk_pipeline_cache_object_ops radv_shader_ops")]
    assert shader_create.index("vk_pipeline_cache_create_and_insert_object") < shader_create.index('"shader_artifact_resolve')
    assert shader_create.index("if (shader_obj)") < shader_create.index('"shader_artifact_resolve')
    assert "binary->total_size" in shader_create
    assert "cache=native_radv" in shader_create


def test_native_cache_parser_keeps_round03_log_compatibility():
    parsed = parse_qas07_events([
        "QAS07_CACHE pipeline_lookup result=miss type=1 internal=0 app_cache=1",
        "QAS07_CACHE pipeline_insert type=1 shaders=2 inserted=1",
    ])
    assert [event["event"] for event in parsed["events"]] == ["cache_lookup", "cache_insert"]
    assert parsed["events"][1]["fields"]["key"] is None


def test_resource_pressure_uses_existing_read_only_amdgpu_queries():
    source = (ROOT / "mesa/src/amd/vulkan/radv_device_memory.c").read_text()
    for counter in ("RADEON_NUM_BYTES_MOVED", "RADEON_NUM_EVICTIONS", "RADEON_VRAM_USAGE",
                    "RADEON_GTT_USAGE", "RADEON_ALLOCATED_VRAM", "RADEON_ALLOCATED_GTT"):
        assert counter in source
    assert "QAS03_SAMPLE" in source
    assert "device-wide cumulative counters" in source


def test_scheduler_remains_observational_and_cpu_scoped():
    parsed = parse_qas07_events([
        "QAS07_SCHED queue_submit_end family=0 queue=0 result=0 cpu_submit_ns=1000",
    ])
    event = parsed["events"][0]
    assert event["scope"] == "RADV_queue_CPU_submit"
    assert event["fields"]["duration"] == 1000
    assert any("not GPU execution time" in limitation for limitation in parsed["limitations"])


def test_native_resource_ids_correlate_create_binding_and_memory_lifetime():
    parsed = parse_qas07_events([
        "QAS07_RESOURCE memory_alloc_success size=8192 bo_size=8192 type=0 heap=0 internal=0 resource_id=41",
        "QAS07_RESOURCE buffer_create size=4096 usage=128 flags=0 sparse=0 has_bo=0 resource_id=42",
        "QAS07_RESOURCE buffer_bind offset=256 range=4096 bo_size=8192 heap=0 buffer_id=42 memory_id=41",
        "QAS07_RESOURCE memory_map_success offset=0 size=8192 heap=0 flags=0 resource_id=41",
        "QAS07_RESOURCE memory_unmap_success heap=0 nested_map=0 resource_id=41",
        "QAS07_RESOURCE memory_free size=8192 bo_size=8192 heap=0 resource_id=41",
        "QAS07_RESOURCE image_create width=128 height=128 depth=1 format=37 usage=16 flags=0 mips=1 layers=1 samples=1 resource_id=43",
        "QAS07_RESOURCE image_bind plane=0 offset=0 range=16384 bo_size=32768 heap=0 disjoint=0 image_id=43 memory_id=41",
        "QAS07_RESOURCE image_destroy width=128 height=128 depth=1 format=37 usage=16 flags=0 mips=1 layers=1 resource_id=43",
    ])
    events = parsed["events"]
    assert events[0]["fields"]["resource_id"] == 41
    assert events[2]["fields"]["buffer_id"] == 42
    assert events[2]["fields"]["memory_id"] == 41
    assert events[3]["fields"]["resource_id"] == events[5]["fields"]["resource_id"]
    assert events[7]["fields"]["image_id"] == 43
    assert events[7]["fields"]["memory_id"] == 41
    assert events[8]["fields"]["resource_id"] == 43


def test_native_compile_admission_is_distinct_from_gpu_queue_scheduling():
    parsed = parse_qas07_events([
        "QAS07_SCHED compile_admission_begin active=2 limit=3 peak=3 waited=1",
        "QAS07_SCHED compile_admission_end active=1 limit=3 duration_ns=900000",
    ])
    assert [e["event"] for e in parsed["events"]] == [
        "compile_admission_begin", "compile_admission_end"]
    assert parsed["events"][0]["scope"] == "RADV_Xclipse_shader_compile_admission"
    assert parsed["events"][1]["fields"]["duration_ns"] == 900000
    assert any("does not provide semantic priority classes" in x for x in parsed["limitations"])


def test_native_resource_ids_are_assigned_and_emitted_by_radv_objects():
    mesa = ROOT / "mesa/src/amd/vulkan"
    diag_h = (ROOT / "quasar/include/quasar_diagnostics.h").read_text()
    diag_c = (ROOT / "quasar/src/quasar_diagnostics.c").read_text()
    assert "quasar_resource_id_next" in diag_h
    assert "atomic_fetch_add_explicit" in diag_c
    for header in ("radv_buffer.h", "radv_image.h", "radv_device_memory.h"):
        assert "uint64_t quasar_id;" in (mesa / header).read_text()
    for source, needles in {
        "radv_buffer.c": ("buffer->quasar_id = quasar_resource_id_next()", "buffer_id=%", "memory_id=%", "resource_id=%"),
        "radv_image.c": ("image->quasar_id = quasar_resource_id_next()", "image_id=%", "memory_id=%", "resource_id=%"),
        "radv_device_memory.c": ("mem->quasar_id = quasar_resource_id_next()", "resource_id=%"),
    }.items():
        text = (mesa / source).read_text()
        assert all(n in text for n in needles), source


def test_native_compile_gate_emits_admission_events_at_existing_gate():
    gate = (ROOT / "mesa/src/amd/vulkan/radv_magellan_compile.h").read_text()
    shader = (ROOT / "mesa/src/amd/vulkan/radv_shader.c").read_text()
    assert "compile_admission_begin" in gate
    assert "compile_admission_end" in gate
    assert "radv_magellan_compile_begin(compiler_info->hw.xclipse940, compiler_info->quasar_native," in shader
    assert "radv_magellan_compile_end(compile_entered, compiler_info->quasar_native)" in shader
    assert "quasar_native_task_begin" in gate and "quasar_native_task_end" in gate


def test_qas_artifact_policy_controls_native_radv_cache_persistence():
    options = (ROOT / "quasar/include/quasar_options.h").read_text()
    device = (ROOT / "mesa/src/amd/vulkan/radv_device.c").read_text()
    assert "quasar_artifact_cache_native_disk_enabled" in options
    assert '"QUASAR_ARTIFACT_CACHE_DISK"' in options
    init = device[device.index("radv_device_init_memory_cache("):device.index("radv_device_finish_memory_cache(")]
    assert ".skip_disk_cache = !quasar_artifact_cache_native_disk_enabled()" in init
    assert "weak_ref = true" in init


def test_scheduler_uses_fair_native_fifo_admission_and_qas_job_override():
    gate = (ROOT / "mesa/src/amd/vulkan/radv_magellan_compile.h").read_text()
    assert "radv_magellan_compile_waiters" in gate
    assert "pthread_cond_broadcast" in gate
    assert '"QUASAR_SCHEDULER_COMPILE_JOBS"' in gate
    assert "registered_waiter" in gate


def test_resource_binding_objects_retain_suballocation_coordinates():
    mesa = ROOT / "mesa/src/amd/vulkan"
    buffer_h = (mesa / "radv_buffer.h").read_text()
    image_h = (mesa / "radv_image.h").read_text()
    memory_h = (mesa / "radv_device_memory.h").read_text()
    buffer_c = (mesa / "radv_buffer.c").read_text()
    image_c = (mesa / "radv_image.c").read_text()
    memory_c = (mesa / "radv_device_memory.c").read_text()
    assert "quasar_memory_offset" in buffer_h and "quasar_memory_range" in buffer_h
    assert "quasar_memory_id" in image_h and "quasar_memory_offset" in image_h
    assert "quasar_memory_type_index" in memory_h
    assert "buffer->quasar_memory_id = mem->quasar_id" in buffer_c
    assert "image->bindings[bind_idx].quasar_memory_id = mem->quasar_id" in image_c
    assert "mem->quasar_memory_type_index = pAllocateInfo->memoryTypeIndex" in memory_c


def test_parser_accepts_round06_native_scheduler_and_memory_type_fields():
    parsed = parse_qas07_events([
        "QAS07_SCHED compile_admission_begin active=2 limit=3 peak=3 waited=1 waiters=4",
        "QAS07_RESOURCE buffer_bind offset=256 range=4096 bo_size=8192 type=2 heap=1 buffer_id=42 memory_id=41",
        "QAS07_RESOURCE image_bind plane=1 offset=4096 range=8192 bo_size=32768 type=3 heap=0 disjoint=1 image_id=43 memory_id=41",
    ])
    assert parsed["events"][0]["fields"]["waiters"] == 4
    assert parsed["events"][1]["fields"]["memory_type"] == 2
    assert parsed["events"][2]["fields"]["memory_type"] == 3


def test_buffer_destroy_parser_accepts_native_suballocation_lifetime_fields():
    parsed = parse_qas07_events([
        "QAS07_RESOURCE buffer_destroy size=4096 usage=128 flags=0 resource_id=42 memory_id=41 offset=256 range=4096",
    ])
    fields = parsed["events"][0]["fields"]
    assert fields["resource_id"] == 42
    assert fields["memory_id"] == 41
    assert fields["offset"] == 256
    assert fields["range"] == 4096


def test_qnil_is_linked_into_radv_and_hooks_native_paths():
    root = ROOT
    qnil = (root / "quasar/native/quasar_native.c").read_text()
    header = (root / "quasar/native/quasar_native.h").read_text()
    meson = (root / "mesa/src/amd/vulkan/meson.build").read_text()
    device_h = (root / "mesa/src/amd/vulkan/radv_device.h").read_text()
    device_c = (root / "mesa/src/amd/vulkan/radv_device.c").read_text()
    cache = (root / "mesa/src/amd/vulkan/radv_pipeline_cache.c").read_text()
    resource = (root / "mesa/src/amd/vulkan/radv_device_memory.c").read_text()
    assert "QUASAR_NATIVE_API_VERSION" in header
    assert "QUASAR_NATIVE_EVENT_CAPACITY" in header
    assert "atomic_flag_test_and_set_explicit" in qnil
    assert "dropped_events" in qnil
    assert "native/quasar_native.c" in meson
    assert "struct quasar_native_context quasar_native" in device_h
    assert "quasar_native_init" in device_c and "quasar_native_finish" in device_c
    assert "quasar_native_artifact_lookup" in cache and "quasar_native_artifact_insert" in cache
    assert "quasar_native_resource_alloc" in resource and "quasar_native_resource_free" in resource
    assert "quasar_native_resource_create" in (root / "mesa/src/amd/vulkan/radv_buffer.c").read_text()
    assert "quasar_native_resource_destroy" in (root / "mesa/src/amd/vulkan/radv_image.c").read_text()


def test_qnil_controller_is_explicitly_advisory_and_does_not_advertise_unsupported_controls():
    header = (ROOT / "quasar/native/quasar_native.h").read_text()
    readme = (ROOT / "quasar/native/README.md").read_text()
    assert "QNIL_ACTION_RECOMMENDATION" in header
    assert "QNIL_ACTION_UNSUPPORTED" in header
    assert "QUASAR_NATIVE_CAP_TASK_PRIORITY" in header
    assert "No QAS-02 JSON import" in readme
    assert "does not add priority queues" in readme


def test_native_ipc_worker_is_optional_and_joined_before_qnil_teardown():
    root = Path(__file__).resolve().parents[3]
    device = (root / "mesa/src/amd/vulkan/radv_device.c").read_text()
    device_header = (root / "mesa/src/amd/vulkan/radv_device.h").read_text()
    meson = (root / "mesa/src/amd/vulkan/meson.build").read_text()
    assert 'quasar_cached_environment("QUASAR_NATIVE_IPC_SOCKET")' in device
    assert "quasar_native_ipc_start" in device
    assert "quasar_native_ipc_stop" in device
    assert device.index("quasar_native_ipc_stop") < device.index("quasar_native_finish")
    assert "struct quasar_native_ipc quasar_native_ipc" in device_header
    assert "native/bridge/quasar_native_ipc.c" in meson
    assert "native/bridge/quasar_native_exporter.c" in meson


def test_native_policy_endpoint_is_owned_by_radv_device_and_uses_qnil_setter():
    root = ROOT
    policy_c = (root / "quasar/native/bridge/quasar_native_policy.c").read_text()
    policy_h = (root / "quasar/native/bridge/quasar_native_policy.h").read_text()
    device_h = (root / "mesa/src/amd/vulkan/radv_device.h").read_text()
    device_c = (root / "mesa/src/amd/vulkan/radv_device.c").read_text()
    meson = (root / "mesa/src/amd/vulkan/meson.build").read_text()
    assert "quasar_native_set_module_enabled" in policy_c
    assert "SO_PEERCRED" in policy_c
    assert "policy_query" in policy_c
    assert "struct quasar_native_policy_server quasar_native_policy" in device_h
    assert 'quasar_cached_environment("QUASAR_NATIVE_POLICY_SOCKET")' in device_c
    assert "quasar_native_policy_start" in device_c
    assert "quasar_native_policy_stop" in device_c
    assert device_c.index("quasar_native_policy_stop") < device_c.index("quasar_native_ipc_stop")
    assert "native/bridge/quasar_native_policy.c" in meson
    assert "QUASAR_NATIVE_POLICY_PATH_MAX" in policy_h
