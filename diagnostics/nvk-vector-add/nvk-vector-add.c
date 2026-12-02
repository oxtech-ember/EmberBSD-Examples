/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#define _NETBSD_SOURCE
#define _DARWIN_C_SOURCE
#include <sys/stat.h>
#include <sys/types.h>
#if defined(__NetBSD__)
#include <sys/param.h>
#include <sys/time.h>
#include <sys/uio.h>
#include <sys/ktrace.h>
#endif
#if defined(__linux__)
#include <sys/sysmacros.h>
#endif

#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <vulkan/vulkan.h>

#define VECTOR_LENGTH 256
#define GROUP_SIZE 64
#define FENCE_TIMEOUT_NS UINT64_C(5000000000)

struct vectors {
	int32_t a[VECTOR_LENGTH];
	int32_t b[VECTOR_LENGTH];
	int32_t before;
	int32_t sum[VECTOR_LENGTH];
	int32_t after;
};

#define VK_CHECK(call) do {						\
	VkResult result = (call);					\
	if (result != VK_SUCCESS) {					\
		fprintf(stderr, "%s returned %d\n", #call, (int)result);	\
		goto out;						\
	}								\
} while (0)

static bool
has_device_identity(VkPhysicalDevice device)
{
	VkExtensionProperties *extensions;
	uint32_t count;
	bool pci = false, drm = false;

	if (vkEnumerateDeviceExtensionProperties(device, NULL, &count, NULL)
	    != VK_SUCCESS || count == 0)
		return false;
	extensions = calloc(count, sizeof(*extensions));
	if (extensions == NULL)
		return false;
	if (vkEnumerateDeviceExtensionProperties(device, NULL, &count, extensions)
	    == VK_SUCCESS) {
		for (uint32_t i = 0; i < count; i++) {
			pci |= strcmp(extensions[i].extensionName,
			    VK_EXT_PCI_BUS_INFO_EXTENSION_NAME) == 0;
			drm |= strcmp(extensions[i].extensionName,
			    VK_EXT_PHYSICAL_DEVICE_DRM_EXTENSION_NAME) == 0;
		}
	}
	free(extensions);
	return pci && drm;
}

static VkPhysicalDevice
find_nvk(VkInstance instance, const char *expected_pci, const char *render_node,
    const struct stat *render_stat, float *timestamp_period)
{
	VkPhysicalDevice *devices = NULL, match = VK_NULL_HANDLE;
	uint32_t count;

	VK_CHECK(vkEnumeratePhysicalDevices(instance, &count, NULL));
	if (count == 0)
		goto out;
	devices = calloc(count, sizeof(*devices));
	if (devices == NULL) {
		perror("calloc physical devices");
		goto out;
	}
	VK_CHECK(vkEnumeratePhysicalDevices(instance, &count, devices));
	for (uint32_t i = 0; i < count; i++) {
		VkPhysicalDeviceProperties ordinary;
		VkPhysicalDeviceDrmPropertiesEXT drm = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRM_PROPERTIES_EXT,
		};
		VkPhysicalDevicePCIBusInfoPropertiesEXT pci = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PCI_BUS_INFO_PROPERTIES_EXT,
			.pNext = &drm,
		};
		VkPhysicalDeviceDriverProperties driver = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES,
			.pNext = &pci,
		};
		VkPhysicalDeviceProperties2 props = {
			.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2,
			.pNext = &driver,
		};
		char bdf[48];

		vkGetPhysicalDeviceProperties(devices[i], &ordinary);
		if (ordinary.vendorID != 0x10de || ordinary.deviceID != 0x2c18 ||
		    ordinary.deviceType != VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ||
		    ordinary.apiVersion < VK_API_VERSION_1_2 ||
		    !has_device_identity(devices[i]))
			continue;
		vkGetPhysicalDeviceProperties2(devices[i], &props);
		snprintf(bdf, sizeof(bdf), "%04x:%02x:%02x.%x",
		    pci.pciDomain, pci.pciBus, pci.pciDevice, pci.pciFunction);
		if (driver.driverID != VK_DRIVER_ID_MESA_NVK ||
		    strcmp(bdf, expected_pci) != 0 || !drm.hasRender ||
		    drm.renderMajor != (int64_t)major(render_stat->st_rdev) ||
		    drm.renderMinor != (int64_t)minor(render_stat->st_rdev))
			continue;
		match = devices[i];
		*timestamp_period = props.properties.limits.timestampPeriod;
		printf("driver=%s driver_id=%d driver_info=%s driver_version=0x%08x\n",
		    driver.driverName, (int)driver.driverID, driver.driverInfo,
		    props.properties.driverVersion);
		printf("device=%s id=10de:2c18 pci=%s render=%s rdev=%" PRId64 ":%" PRId64
		    " vulkan=%u.%u.%u\n", props.properties.deviceName, bdf, render_node,
		    drm.renderMajor, drm.renderMinor, VK_API_VERSION_MAJOR(ordinary.apiVersion),
		    VK_API_VERSION_MINOR(ordinary.apiVersion),
		    VK_API_VERSION_PATCH(ordinary.apiVersion));
		break;
	}
out:
	free(devices);
	if (match == VK_NULL_HANDLE)
		fprintf(stderr, "No NVK 10de:2c18 device with PCI %s and render node %s\n",
		    expected_pci, render_node);
	return match;
}

static bool
find_queue(VkPhysicalDevice physical, uint32_t *index, uint32_t *timestamp_bits)
{
	VkQueueFamilyProperties *families;
	uint32_t count;
	bool found = false;

	vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, NULL);
	if (count == 0)
		return false;
	families = calloc(count, sizeof(*families));
	if (families == NULL)
		return false;
	vkGetPhysicalDeviceQueueFamilyProperties(physical, &count, families);
	for (uint32_t i = 0; i < count; i++) {
		if (families[i].queueCount > 0 &&
		    (families[i].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0 &&
		    families[i].timestampValidBits > 0 &&
		    families[i].timestampValidBits <= 64) {
			*index = i;
			*timestamp_bits = families[i].timestampValidBits;
			found = true;
			break;
		}
	}
	free(families);
	return found;
}

static uint32_t
find_memory(VkPhysicalDevice physical, uint32_t allowed, bool *coherent)
{
	VkPhysicalDeviceMemoryProperties props;
	uint32_t visible = UINT32_MAX;

	*coherent = false;
	vkGetPhysicalDeviceMemoryProperties(physical, &props);
	for (uint32_t i = 0; i < props.memoryTypeCount; i++) {
		VkMemoryPropertyFlags flags = props.memoryTypes[i].propertyFlags;

		if ((allowed & (UINT32_C(1) << i)) == 0 ||
		    (flags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) == 0)
			continue;
		if ((flags & VK_MEMORY_PROPERTY_HOST_COHERENT_BIT) != 0) {
			*coherent = true;
			return i;
		}
		visible = i;
	}
	return visible;
}

static uint32_t *
read_shader(const char *path, size_t *size)
{
	FILE *stream;
	uint32_t *words = NULL;
	long length;

	stream = fopen(path, "rb");
	if (stream == NULL) {
		perror(path);
		return NULL;
	}
	if (fseek(stream, 0, SEEK_END) == 0 && (length = ftell(stream)) >= 20 &&
	    length % 4 == 0 && fseek(stream, 0, SEEK_SET) == 0) {
		*size = (size_t)length;
		words = malloc(*size);
		if (words != NULL &&
		    (fread(words, 1, *size, stream) != *size ||
		    words[0] != UINT32_C(0x07230203))) {
			free(words);
			words = NULL;
		}
	}
	fclose(stream);
	if (words == NULL)
		fprintf(stderr, "%s: could not read the SPIR-V shader\n", path);
	return words;
}

static bool
trace_round(int round, const char *event)
{
#if defined(__NetBSD__)
	char data[48];
	int length = snprintf(data, sizeof(data), "round=%d %s", round, event);

	if (length < 0 || (size_t)length >= sizeof(data))
		return false;
	if (utrace("nvk-vector-add", data, (size_t)length + 1) != 0) {
		perror("utrace");
		return false;
	}
#else
	(void)round;
	(void)event;
#endif
	return true;
}

int
main(int argc, char **argv)
{
	VkInstance instance = VK_NULL_HANDLE;
	VkDevice device = VK_NULL_HANDLE;
	VkBuffer buffer = VK_NULL_HANDLE;
	VkDeviceMemory memory = VK_NULL_HANDLE;
	VkShaderModule shader = VK_NULL_HANDLE;
	VkDescriptorSetLayout set_layout = VK_NULL_HANDLE;
	VkDescriptorPool pool = VK_NULL_HANDLE;
	VkPipelineLayout layout = VK_NULL_HANDLE;
	VkPipeline pipeline = VK_NULL_HANDLE;
	VkCommandPool command_pool = VK_NULL_HANDLE;
	VkQueryPool queries = VK_NULL_HANDLE;
	VkFence fence = VK_NULL_HANDLE;
	VkPhysicalDevice physical;
	VkQueue queue;
	VkCommandBuffer commands;
	VkDescriptorSet set;
	VkMemoryRequirements mr;
	struct vectors *vectors = NULL;
	struct stat render_stat;
	uint32_t family, timestamp_bits, memory_type, *code = NULL;
	size_t code_size;
	float timestamp_period, priority = 1.0f;
	bool coherent;
	int status = EXIT_FAILURE;

	if (argc != 4) {
		fprintf(stderr, "Usage: %s pci-bdf render-node shader.spv\n", argv[0]);
		return EXIT_FAILURE;
	}
	if (stat(argv[2], &render_stat) != 0) {
		perror(argv[2]);
		return EXIT_FAILURE;
	}
	if (!S_ISCHR(render_stat.st_mode)) {
		fprintf(stderr, "%s is not a character device\n", argv[2]);
		return EXIT_FAILURE;
	}
	code = read_shader(argv[3], &code_size);
	if (code == NULL)
		return EXIT_FAILURE;

	const VkApplicationInfo app = {
		.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
		.pApplicationName = "nvk-vector-add",
		.apiVersion = VK_API_VERSION_1_2,
	};
	const VkInstanceCreateInfo instance_info = {
		.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO, .pApplicationInfo = &app,
	};
	VK_CHECK(vkCreateInstance(&instance_info, NULL, &instance));
	physical = find_nvk(instance, argv[1], argv[2], &render_stat, &timestamp_period);
	if (physical == VK_NULL_HANDLE)
		goto out;
	if (!find_queue(physical, &family, &timestamp_bits) || timestamp_period <= 0) {
		fprintf(stderr, "No timestamp-capable NVK compute queue\n");
		goto out;
	}
	printf("compute_family=%u timestamp_bits=%u timestamp_period_ns=%.6g\n",
	    family, timestamp_bits, timestamp_period);

	const VkDeviceQueueCreateInfo queue_info = {
		.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
		.queueFamilyIndex = family, .queueCount = 1, .pQueuePriorities = &priority,
	};
	const VkDeviceCreateInfo device_info = {
		.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
		.queueCreateInfoCount = 1, .pQueueCreateInfos = &queue_info,
	};
	VK_CHECK(vkCreateDevice(physical, &device_info, NULL, &device));
	vkGetDeviceQueue(device, family, 0, &queue);

	const VkBufferCreateInfo buffer_info = {
		.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = sizeof(*vectors),
		.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
	};
	VK_CHECK(vkCreateBuffer(device, &buffer_info, NULL, &buffer));
	vkGetBufferMemoryRequirements(device, buffer, &mr);
	memory_type = find_memory(physical, mr.memoryTypeBits, &coherent);
	if (memory_type == UINT32_MAX) {
		fprintf(stderr, "No host-visible NVK buffer memory\n");
		goto out;
	}
	const VkMemoryAllocateInfo memory_info = {
		.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
		.allocationSize = mr.size, .memoryTypeIndex = memory_type,
	};
	VK_CHECK(vkAllocateMemory(device, &memory_info, NULL, &memory));
	VK_CHECK(vkBindBufferMemory(device, buffer, memory, 0));
	void *mapped;
	VK_CHECK(vkMapMemory(device, memory, 0, VK_WHOLE_SIZE, 0, &mapped));
	vectors = mapped;

	const VkDescriptorSetLayoutBinding binding = {
		.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		.descriptorCount = 1, .stageFlags = VK_SHADER_STAGE_COMPUTE_BIT,
	};
	const VkDescriptorSetLayoutCreateInfo set_info = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
		.bindingCount = 1, .pBindings = &binding,
	};
	VK_CHECK(vkCreateDescriptorSetLayout(device, &set_info, NULL, &set_layout));
	const VkDescriptorPoolSize slots = {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1};
	const VkDescriptorPoolCreateInfo pool_info = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
		.maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &slots,
	};
	VK_CHECK(vkCreateDescriptorPool(device, &pool_info, NULL, &pool));
	const VkDescriptorSetAllocateInfo allocate_set = {
		.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = pool,
		.descriptorSetCount = 1, .pSetLayouts = &set_layout,
	};
	VK_CHECK(vkAllocateDescriptorSets(device, &allocate_set, &set));
	const VkDescriptorBufferInfo descriptor = {
		.buffer = buffer, .offset = 0, .range = sizeof(*vectors),
	};
	const VkWriteDescriptorSet write = {
		.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = set, .dstBinding = 0,
		.descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
		.pBufferInfo = &descriptor,
	};
	vkUpdateDescriptorSets(device, 1, &write, 0, NULL);

	const VkPipelineLayoutCreateInfo layout_info = {
		.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
		.setLayoutCount = 1, .pSetLayouts = &set_layout,
	};
	VK_CHECK(vkCreatePipelineLayout(device, &layout_info, NULL, &layout));
	const VkShaderModuleCreateInfo shader_info = {
		.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = code_size, .pCode = code,
	};
	VK_CHECK(vkCreateShaderModule(device, &shader_info, NULL, &shader));
	const VkComputePipelineCreateInfo pipe_info = {
		.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO, .layout = layout,
		.stage = {
			.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
			.stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = shader, .pName = "main",
		},
	};
	VK_CHECK(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &pipe_info, NULL, &pipeline));

	const VkCommandPoolCreateInfo command_pool_info = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .queueFamilyIndex = family,
	};
	VK_CHECK(vkCreateCommandPool(device, &command_pool_info, NULL, &command_pool));
	const VkCommandBufferAllocateInfo command_info = {
		.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = command_pool,
		.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1,
	};
	VK_CHECK(vkAllocateCommandBuffers(device, &command_info, &commands));
	const VkQueryPoolCreateInfo query_info = {
		.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO,
		.queryType = VK_QUERY_TYPE_TIMESTAMP, .queryCount = 2,
	};
	VK_CHECK(vkCreateQueryPool(device, &query_info, NULL, &queries));
	const VkFenceCreateInfo fence_info = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	VK_CHECK(vkCreateFence(device, &fence_info, NULL, &fence));
	const VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	const VkMemoryBarrier host_to_gpu = {
		.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_HOST_WRITE_BIT,
		.dstAccessMask = VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT,
	};
	const VkMemoryBarrier gpu_to_host = {
		.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER, .srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT,
		.dstAccessMask = VK_ACCESS_HOST_READ_BIT,
	};
	VK_CHECK(vkBeginCommandBuffer(commands, &begin));
	vkCmdResetQueryPool(commands, queries, 0, 2);
	vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_HOST_BIT, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT,
	    0, 1, &host_to_gpu, 0, NULL, 0, NULL);
	vkCmdBindPipeline(commands, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline);
	vkCmdBindDescriptorSets(commands, VK_PIPELINE_BIND_POINT_COMPUTE, layout, 0, 1, &set, 0, NULL);
	vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, queries, 0);
	vkCmdDispatch(commands, VECTOR_LENGTH / GROUP_SIZE, 1, 1);
	vkCmdWriteTimestamp(commands, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, queries, 1);
	vkCmdPipelineBarrier(commands, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_PIPELINE_STAGE_HOST_BIT,
	    0, 1, &gpu_to_host, 0, NULL, 0, NULL);
	VK_CHECK(vkEndCommandBuffer(commands));

	const VkMappedMemoryRange range = {
		.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE, .memory = memory,
		.offset = 0, .size = VK_WHOLE_SIZE,
	};
	const VkSubmitInfo submit = {
		.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .commandBufferCount = 1,
		.pCommandBuffers = &commands,
	};
	const uint64_t timestamp_mask = timestamp_bits == 64 ? UINT64_MAX :
	    (UINT64_C(1) << timestamp_bits) - 1;
	fflush(stdout);
	for (int round = 0; round < 2; round++) {
		int32_t expected[VECTOR_LENGTH];
		uint64_t timestamps[2], ticks;
		const int32_t guard = INT32_C(0x13579bdf);

		for (int i = 0; i < VECTOR_LENGTH; i++) {
			vectors->a[i] = i - 128 + round * 17;
			vectors->b[i] = 3 * i + 7 - round * 18;
			expected[i] = vectors->a[i] + vectors->b[i];
			vectors->sum[i] = INT32_MIN;
		}
		vectors->before = vectors->after = guard;
		if (!coherent)
			VK_CHECK(vkFlushMappedMemoryRanges(device, 1, &range));
		VK_CHECK(vkResetFences(device, 1, &fence));
		if (!trace_round(round + 1, "submit"))
			goto out;
		VK_CHECK(vkQueueSubmit(queue, 1, &submit, fence));
		VkResult wait = vkWaitForFences(device, 1, &fence, VK_TRUE, FENCE_TIMEOUT_NS);
		if (wait != VK_SUCCESS) {
			fprintf(stderr, "NVK fence did not complete in round %d (%d)\n",
			    round + 1, (int)wait);
			fflush(stderr);
			/* A failed wait can leave work pending. Exit without an unbounded wait. */
			_Exit(EXIT_FAILURE);
		}
		if (!trace_round(round + 1, "fence=complete"))
			goto out;
		VK_CHECK(vkGetQueryPoolResults(device, queries, 0, 2, sizeof(timestamps),
		    timestamps, sizeof(timestamps[0]), VK_QUERY_RESULT_64_BIT));
		ticks = (timestamps[1] - timestamps[0]) & timestamp_mask;
		if (ticks == 0) {
			fprintf(stderr, "GPU timestamps did not advance in round %d\n", round + 1);
			goto out;
		}
		if (!coherent)
			VK_CHECK(vkInvalidateMappedMemoryRanges(device, 1, &range));
		if (vectors->before != guard || vectors->after != guard) {
			fprintf(stderr, "Output guard changed in round %d\n", round + 1);
			goto out;
		}
		for (int i = 0; i < VECTOR_LENGTH; i++) {
			if (vectors->sum[i] != expected[i]) {
				fprintf(stderr, "Round %d index %d expected %" PRId32 " got %" PRId32 "\n",
				    round + 1, i, expected[i], vectors->sum[i]);
				goto out;
			}
		}
		if (!trace_round(round + 1, "cpu_match=256"))
			goto out;
		printf("round=%d cpu_match=%d fence=complete gpu_ticks=%" PRIu64
		    " gpu_ns=%.3f first=%" PRId32 " last=%" PRId32 "\n",
		    round + 1, VECTOR_LENGTH, ticks, (double)ticks * timestamp_period,
		    vectors->sum[0], vectors->sum[VECTOR_LENGTH - 1]);
		fflush(stdout);
	}
	status = EXIT_SUCCESS;
out:
	free(code);
	if (device != VK_NULL_HANDLE) {
		vkDestroyCommandPool(device, command_pool, NULL);
		vkDestroyFence(device, fence, NULL);
		vkDestroyQueryPool(device, queries, NULL);
		vkDestroyPipeline(device, pipeline, NULL);
		vkDestroyShaderModule(device, shader, NULL);
		vkDestroyPipelineLayout(device, layout, NULL);
		vkDestroyDescriptorPool(device, pool, NULL);
		vkDestroyDescriptorSetLayout(device, set_layout, NULL);
		if (vectors != NULL)
			vkUnmapMemory(device, memory);
		vkDestroyBuffer(device, buffer, NULL);
		vkFreeMemory(device, memory, NULL);
		vkDestroyDevice(device, NULL);
	}
	if (instance != VK_NULL_HANDLE)
		vkDestroyInstance(instance, NULL);
	return status;
}
