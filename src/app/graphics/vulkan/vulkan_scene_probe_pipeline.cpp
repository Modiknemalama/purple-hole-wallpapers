#include "app/graphics/vulkan/vulkan_scene_probe_pipeline.h"

#include <array>
#include <cstdint>
#include <fstream>
#include <string>
#include <vector>

namespace gargantua::graphics {
namespace {

constexpr std::uint32_t kSpirvMagic = 0x07230203U;

std::string vkResultText(const char* operation, VkResult result) {
    return std::string(operation) + " failed with VkResult " +
           std::to_string(static_cast<int>(result));
}

bool readSpirv(const std::string& path, std::vector<std::uint32_t>& words,
               std::string& error) {
    std::ifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) {
        error = "Cannot open SPIR-V file: " + path;
        return false;
    }

    const std::streamoff byte_count = input.tellg();
    if (byte_count < static_cast<std::streamoff>(sizeof(std::uint32_t)) ||
        byte_count % static_cast<std::streamoff>(sizeof(std::uint32_t)) != 0) {
        error = "SPIR-V file has an invalid byte length: " + path;
        return false;
    }

    words.resize(static_cast<std::size_t>(byte_count) / sizeof(std::uint32_t));
    input.seekg(0, std::ios::beg);
    if (!input.read(reinterpret_cast<char*>(words.data()),
                    static_cast<std::streamsize>(byte_count))) {
        error = "Could not read the complete SPIR-V file: " + path;
        words.clear();
        return false;
    }
    if (words.front() != kSpirvMagic) {
        error = "SPIR-V file has an invalid magic number: " + path;
        words.clear();
        return false;
    }
    return true;
}

bool createShaderModule(VkDevice device, const std::vector<std::uint32_t>& words,
                        VkShaderModule& module, std::string& error,
                        const char* stage_name) {
    VkShaderModuleCreateInfo create_info{};
    create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    create_info.codeSize = words.size() * sizeof(std::uint32_t);
    create_info.pCode = words.data();

    const VkResult result =
        vkCreateShaderModule(device, &create_info, nullptr, &module);
    if (result != VK_SUCCESS) {
        error = vkResultText(stage_name, result);
        return false;
    }
    return true;
}

}  // namespace

VulkanSceneProbePipeline::~VulkanSceneProbePipeline() {
    shutdown();
}

bool VulkanSceneProbePipeline::initialize(
    VulkanContext& context, VkRenderPass compatible_render_pass,
    VkDescriptorSetLayout descriptor_set_layout,
    const std::string& vertex_spirv_path,
    const std::string& fragment_spirv_path, std::string& error) {
    error.clear();
    if (context_ != nullptr) {
        error = "VulkanSceneProbePipeline is already initialized.";
        return false;
    }
    if (!context.initialized() || compatible_render_pass == VK_NULL_HANDLE ||
        descriptor_set_layout == VK_NULL_HANDLE) {
        error = "Scene probe pipeline requires a context, render pass and descriptor layout.";
        return false;
    }

    std::vector<std::uint32_t> vertex_words;
    std::vector<std::uint32_t> fragment_words;
    if (!readSpirv(vertex_spirv_path, vertex_words, error) ||
        !readSpirv(fragment_spirv_path, fragment_words, error)) {
        return false;
    }

    context_ = &context;
    VkShaderModule vertex_module = VK_NULL_HANDLE;
    VkShaderModule fragment_module = VK_NULL_HANDLE;
    if (!createShaderModule(context.device(), vertex_words, vertex_module, error,
                            "vkCreateShaderModule(vertex)") ||
        !createShaderModule(context.device(), fragment_words, fragment_module, error,
                            "vkCreateShaderModule(fragment)")) {
        if (vertex_module != VK_NULL_HANDLE) {
            vkDestroyShaderModule(context.device(), vertex_module, nullptr);
        }
        shutdown();
        return false;
    }

    VkPipelineLayoutCreateInfo layout_info{};
    layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    layout_info.setLayoutCount = 1;
    layout_info.pSetLayouts = &descriptor_set_layout;
    VkResult result = vkCreatePipelineLayout(context.device(), &layout_info, nullptr,
                                             &pipeline_layout_);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkCreatePipelineLayout(Scene probe)", result);
        vkDestroyShaderModule(context.device(), fragment_module, nullptr);
        vkDestroyShaderModule(context.device(), vertex_module, nullptr);
        shutdown();
        return false;
    }

    std::array<VkPipelineShaderStageCreateInfo, 2> stages{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vertex_module;
    stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fragment_module;
    stages[1].pName = "main";

    VkPipelineVertexInputStateCreateInfo vertex_input{};
    vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo input_assembly{};
    input_assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    input_assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    input_assembly.primitiveRestartEnable = VK_FALSE;

    VkPipelineViewportStateCreateInfo viewport{};
    viewport.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewport.viewportCount = 1;
    viewport.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rasterization{};
    rasterization.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterization.depthClampEnable = VK_FALSE;
    rasterization.rasterizerDiscardEnable = VK_FALSE;
    rasterization.polygonMode = VK_POLYGON_MODE_FILL;
    rasterization.cullMode = VK_CULL_MODE_NONE;
    rasterization.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterization.depthBiasEnable = VK_FALSE;
    rasterization.lineWidth = 1.0F;

    VkPipelineMultisampleStateCreateInfo multisample{};
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineColorBlendAttachmentState color_attachment{};
    color_attachment.blendEnable = VK_FALSE;
    color_attachment.colorWriteMask = VK_COLOR_COMPONENT_R_BIT |
                                      VK_COLOR_COMPONENT_G_BIT |
                                      VK_COLOR_COMPONENT_B_BIT |
                                      VK_COLOR_COMPONENT_A_BIT;

    VkPipelineColorBlendStateCreateInfo color_blend{};
    color_blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    color_blend.logicOpEnable = VK_FALSE;
    color_blend.attachmentCount = 1;
    color_blend.pAttachments = &color_attachment;

    constexpr std::array<VkDynamicState, 2> dynamic_states{
        VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR
    };
    VkPipelineDynamicStateCreateInfo dynamic{};
    dynamic.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamic.dynamicStateCount = static_cast<std::uint32_t>(dynamic_states.size());
    dynamic.pDynamicStates = dynamic_states.data();

    VkGraphicsPipelineCreateInfo pipeline_info{};
    pipeline_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    pipeline_info.stageCount = static_cast<std::uint32_t>(stages.size());
    pipeline_info.pStages = stages.data();
    pipeline_info.pVertexInputState = &vertex_input;
    pipeline_info.pInputAssemblyState = &input_assembly;
    pipeline_info.pViewportState = &viewport;
    pipeline_info.pRasterizationState = &rasterization;
    pipeline_info.pMultisampleState = &multisample;
    pipeline_info.pColorBlendState = &color_blend;
    pipeline_info.pDynamicState = &dynamic;
    pipeline_info.layout = pipeline_layout_;
    pipeline_info.renderPass = compatible_render_pass;
    pipeline_info.subpass = 0;

    result = vkCreateGraphicsPipelines(context.device(), VK_NULL_HANDLE, 1,
                                       &pipeline_info, nullptr, &pipeline_);
    vkDestroyShaderModule(context.device(), fragment_module, nullptr);
    vkDestroyShaderModule(context.device(), vertex_module, nullptr);
    if (result != VK_SUCCESS) {
        error = vkResultText("vkCreateGraphicsPipelines(Scene probe)", result);
        shutdown();
        return false;
    }

    error.clear();
    return true;
}

void VulkanSceneProbePipeline::shutdown() noexcept {
    if (context_ != nullptr && context_->device() != VK_NULL_HANDLE) {
        if (pipeline_ != VK_NULL_HANDLE) {
            vkDestroyPipeline(context_->device(), pipeline_, nullptr);
        }
        if (pipeline_layout_ != VK_NULL_HANDLE) {
            vkDestroyPipelineLayout(context_->device(), pipeline_layout_, nullptr);
        }
    }
    context_ = nullptr;
    pipeline_ = VK_NULL_HANDLE;
    pipeline_layout_ = VK_NULL_HANDLE;
}

}  // namespace gargantua::graphics
