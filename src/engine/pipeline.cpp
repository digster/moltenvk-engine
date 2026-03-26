// ==============================================================================
// Render Pass + Graphics Pipeline — Implementation
// ==============================================================================
// This is the most complex file in the hello triangle. Don't be intimidated
// by the length — each section configures one small piece of the pipeline,
// and most are just filling in struct fields with sensible defaults.
//
// The key insight: Vulkan makes you specify EVERYTHING explicitly. OpenGL
// had sensible defaults for most of these settings. Vulkan does not, because
// explicit configuration allows the GPU driver to optimize more aggressively.
// ==============================================================================

#include "engine/pipeline.h"
#include "engine/utils.h"

#include <iostream>

namespace engine {

// ==============================================================================
// Create Shader Module
// ==============================================================================
// Wraps compiled SPIR-V bytecode in a VkShaderModule object.
// This is a thin wrapper — it does not compile the shader, just packages
// the already-compiled binary for Vulkan to use.
VkShaderModule createShaderModule(VkDevice device,
                                   const std::vector<char>& code) {
    VkShaderModuleCreateInfo createInfo{};
    createInfo.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    createInfo.codeSize = code.size();
    // SPIR-V expects uint32_t alignment. reinterpret_cast is safe here because
    // std::vector guarantees contiguous, aligned memory.
    createInfo.pCode = reinterpret_cast<const uint32_t*>(code.data());

    VkShaderModule shaderModule;
    VK_CHECK(vkCreateShaderModule(device, &createInfo, nullptr, &shaderModule));

    return shaderModule;
}

// ==============================================================================
// Create Render Pass
// ==============================================================================
// The render pass is a "blueprint" that describes:
//   - What images (attachments) are involved in rendering
//   - How they should be initialized and finalized
//   - What subpasses (rendering steps) exist
//
// For the hello triangle, we have a single attachment (the swapchain color image)
// and a single subpass that writes to it.
VkRenderPass createRenderPass(VkDevice device, VkFormat swapchainFormat) {

    // --- Color Attachment Description ---
    // Describes the swapchain image we will render to.
    VkAttachmentDescription colorAttachment{};
    colorAttachment.format = swapchainFormat;   // Must match swapchain format
    colorAttachment.samples = VK_SAMPLE_COUNT_1_BIT;  // No multisampling

    // loadOp: What to do with the image at the START of the render pass
    //   CLEAR = fill with a clear color (we choose the color when recording commands)
    //   LOAD  = preserve existing contents
    //   DONT_CARE = contents are undefined (fastest, but contents are garbage)
    colorAttachment.loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;

    // storeOp: What to do with the image at the END of the render pass
    //   STORE = keep the rendered contents (we want to present them!)
    //   DONT_CARE = contents become undefined (used for depth buffers sometimes)
    colorAttachment.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

    // Stencil: We don't use a stencil buffer, so we don't care
    colorAttachment.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    colorAttachment.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;

    // Image layouts: Vulkan images must be in specific layouts for different
    // operations. The render pass handles transitions automatically.
    //   UNDEFINED: We don't care about the previous contents (we are clearing anyway)
    //   PRESENT_SRC_KHR: Ready to be presented to the screen
    colorAttachment.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    colorAttachment.finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;

    // --- Subpass ---
    // A subpass is one step in the render pass. Complex renderers have
    // multiple subpasses (e.g., geometry pass, lighting pass, post-processing).
    // We just have one.
    VkAttachmentReference colorAttachmentRef{};
    colorAttachmentRef.attachment = 0;  // Index into the attachments array
    colorAttachmentRef.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;  // This is a graphics subpass
    subpass.colorAttachmentCount = 1;
    subpass.pColorAttachments = &colorAttachmentRef;
    // Note: pDepthStencilAttachment, pResolveAttachments, etc. are NULL
    // because we don't use depth testing or multisampling yet.

    // --- Subpass Dependency ---
    // This synchronization barrier ensures the swapchain image is ready
    // before we start writing to it. Without this, we might try to render
    // to an image that is still being presented on screen.
    VkSubpassDependency dependency{};
    dependency.srcSubpass = VK_SUBPASS_EXTERNAL;  // Everything before our render pass
    dependency.dstSubpass = 0;                     // Our subpass (index 0)

    // Wait for the color attachment output stage to finish
    dependency.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.srcAccessMask = 0;

    // Before we can write to the color attachment
    dependency.dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    dependency.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;

    // --- Create the Render Pass ---
    VkRenderPassCreateInfo renderPassInfo{};
    renderPassInfo.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    renderPassInfo.attachmentCount = 1;
    renderPassInfo.pAttachments = &colorAttachment;
    renderPassInfo.subpassCount = 1;
    renderPassInfo.pSubpasses = &subpass;
    renderPassInfo.dependencyCount = 1;
    renderPassInfo.pDependencies = &dependency;

    VkRenderPass renderPass;
    VK_CHECK(vkCreateRenderPass(device, &renderPassInfo, nullptr, &renderPass));

    std::cout << "[Engine] Render pass created" << std::endl;

    return renderPass;
}

// ==============================================================================
// Create Graphics Pipeline
// ==============================================================================
// This function configures every stage of the graphics pipeline.
// It is long, but each section is self-contained and well-commented.
VkPipeline createGraphicsPipeline(VkDevice device,
                                    VkRenderPass renderPass,
                                    VkExtent2D swapchainExtent,
                                    VkPipelineLayout& pipelineLayout) {

    // =====================
    // Stage 1: Load Shaders
    // =====================
    // Load the compiled SPIR-V shader binaries from disk.
    // These were compiled from .vert/.frag files by glslc during the build.
    auto vertShaderCode = readFile("build/shaders/triangle.vert.spv");
    auto fragShaderCode = readFile("build/shaders/triangle.frag.spv");

    VkShaderModule vertShaderModule = createShaderModule(device, vertShaderCode);
    VkShaderModule fragShaderModule = createShaderModule(device, fragShaderCode);

    // --- Shader Stage Create Infos ---
    // Tell the pipeline which shader to use for each stage.
    // "main" is the entry point function name in our GLSL shaders.
    VkPipelineShaderStageCreateInfo vertShaderStageInfo{};
    vertShaderStageInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    vertShaderStageInfo.stage = VK_SHADER_STAGE_VERTEX_BIT;
    vertShaderStageInfo.module = vertShaderModule;
    vertShaderStageInfo.pName = "main";
    // pSpecializationInfo allows setting shader constants at pipeline creation
    // time. This is a powerful optimization feature, but not needed here.

    VkPipelineShaderStageCreateInfo fragShaderStageInfo{};
    fragShaderStageInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    fragShaderStageInfo.stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    fragShaderStageInfo.module = fragShaderModule;
    fragShaderStageInfo.pName = "main";

    VkPipelineShaderStageCreateInfo shaderStages[] = {
        vertShaderStageInfo, fragShaderStageInfo
    };

    // =============================
    // Stage 2: Vertex Input State
    // =============================
    // Describes the format of vertex data passed to the vertex shader.
    //
    // For our hello triangle, vertex positions and colors are HARDCODED in the
    // vertex shader itself, so we don't pass any vertex data from the CPU.
    // Both binding and attribute descriptions are empty (count = 0).
    //
    // When we add vertex buffers later, we would specify:
    //   - Binding descriptions: stride (bytes per vertex), input rate
    //   - Attribute descriptions: format, offset for each attribute (position,
    //     color, normal, texture coords, etc.)
    VkPipelineVertexInputStateCreateInfo vertexInputInfo{};
    vertexInputInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    vertexInputInfo.vertexBindingDescriptionCount = 0;    // No vertex buffers
    vertexInputInfo.pVertexBindingDescriptions = nullptr;
    vertexInputInfo.vertexAttributeDescriptionCount = 0;  // No vertex attributes
    vertexInputInfo.pVertexAttributeDescriptions = nullptr;

    // ==============================
    // Stage 3: Input Assembly State
    // ==============================
    // How to interpret the stream of vertices.
    //   TRIANGLE_LIST: Every 3 vertices form one triangle (most common)
    //   TRIANGLE_STRIP: Each new vertex forms a triangle with the previous 2
    //   LINE_LIST: Every 2 vertices form a line
    //   POINT_LIST: Each vertex is a point
    VkPipelineInputAssemblyStateCreateInfo inputAssembly{};
    inputAssembly.sType =
        VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    inputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    inputAssembly.primitiveRestartEnable = VK_FALSE;  // No restart index

    // =============================
    // Stage 4: Dynamic State
    // =============================
    // Some pipeline state can be changed at draw time (without creating a new
    // pipeline). We make viewport and scissor dynamic so we don't need to
    // recreate the pipeline when the window resizes.
    std::vector<VkDynamicState> dynamicStates = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR
    };

    VkPipelineDynamicStateCreateInfo dynamicState{};
    dynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dynamicState.dynamicStateCount =
        static_cast<uint32_t>(dynamicStates.size());
    dynamicState.pDynamicStates = dynamicStates.data();

    // =============================
    // Stage 5: Viewport + Scissor
    // =============================
    // Viewport: transforms normalized device coordinates [-1,1] to pixel
    //   coordinates on screen. Defines what region of the framebuffer to
    //   render to.
    // Scissor: clips rendering to a rectangular region (anything outside
    //   the scissor rectangle is discarded).
    //
    // Since we made these dynamic, we only specify the count here.
    // The actual values are set per-frame via vkCmdSetViewport/vkCmdSetScissor.
    VkPipelineViewportStateCreateInfo viewportState{};
    viewportState.sType =
        VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    viewportState.viewportCount = 1;
    viewportState.scissorCount = 1;

    // =========================
    // Stage 6: Rasterizer
    // =========================
    // Converts triangles into fragments (pixels). This is the stage where
    // the 3D triangle defined by its vertices is "flattened" onto the 2D screen.
    VkPipelineRasterizationStateCreateInfo rasterizer{};
    rasterizer.sType =
        VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;

    // depthClampEnable: clamp fragments beyond near/far plane instead of
    // discarding them. Useful for shadow mapping, not for us.
    rasterizer.depthClampEnable = VK_FALSE;

    // rasterizerDiscardEnable: if true, geometry never reaches the fragment
    // shader. Used for transform feedback. We definitely want fragments!
    rasterizer.rasterizerDiscardEnable = VK_FALSE;

    // polygonMode: How to draw polygons
    //   FILL = solid triangles (what we want)
    //   LINE = wireframe
    //   POINT = just vertices
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;

    // lineWidth: width of rasterized lines (only matters for LINE mode)
    rasterizer.lineWidth = 1.0f;

    // cullMode: Which faces to discard
    //   BACK_BIT = skip triangles facing away from the camera (optimization)
    //   FRONT_BIT = skip triangles facing the camera
    //   NONE = render all triangles (both sides)
    rasterizer.cullMode = VK_CULL_MODE_BACK_BIT;

    // frontFace: Which winding order defines the "front" of a triangle
    //   COUNTER_CLOCKWISE = vertices ordered CCW are front-facing
    //   This must match the winding of your vertex data.
    rasterizer.frontFace = VK_FRONT_FACE_CLOCKWISE;

    // Depth bias: adds a constant offset to depth values. Used for shadow
    // mapping to prevent "shadow acne". Not needed here.
    rasterizer.depthBiasEnable = VK_FALSE;

    // =========================
    // Stage 7: Multisampling
    // =========================
    // Multisampling (MSAA) is an anti-aliasing technique that renders each
    // pixel at multiple sample points and averages them. Smooths jagged edges.
    //
    // Disabled for simplicity. To enable: set rasterizationSamples to
    // VK_SAMPLE_COUNT_4_BIT (or 8) and update the render pass.
    VkPipelineMultisampleStateCreateInfo multisampling{};
    multisampling.sType =
        VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisampling.sampleShadingEnable = VK_FALSE;
    multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    // =========================
    // Stage 8: Color Blending
    // =========================
    // Controls how the fragment shader's output color is combined with the
    // existing color in the framebuffer. Used for transparency, additive
    // blending effects, etc.
    //
    // For opaque rendering: no blending, just overwrite.

    // Per-attachment blending state (one per color attachment)
    VkPipelineColorBlendAttachmentState colorBlendAttachment{};
    // Write all color channels (RGBA)
    colorBlendAttachment.colorWriteMask =
        VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    colorBlendAttachment.blendEnable = VK_FALSE;  // No blending

    // Global blending settings
    VkPipelineColorBlendStateCreateInfo colorBlending{};
    colorBlending.sType =
        VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    colorBlending.logicOpEnable = VK_FALSE;  // No logic operation
    colorBlending.attachmentCount = 1;
    colorBlending.pAttachments = &colorBlendAttachment;

    // =========================
    // Stage 9: Pipeline Layout
    // =========================
    // The pipeline layout describes the resource bindings (uniforms, textures)
    // used by the shaders. Our hello triangle shaders have no uniforms, so
    // the layout is empty.
    //
    // When we add model/view/projection matrices or textures, we will add
    // descriptor set layouts and/or push constant ranges here.
    VkPipelineLayoutCreateInfo pipelineLayoutInfo{};
    pipelineLayoutInfo.sType =
        VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    pipelineLayoutInfo.setLayoutCount = 0;          // No descriptor sets
    pipelineLayoutInfo.pSetLayouts = nullptr;
    pipelineLayoutInfo.pushConstantRangeCount = 0;  // No push constants
    pipelineLayoutInfo.pPushConstantRanges = nullptr;

    VK_CHECK(vkCreatePipelineLayout(device, &pipelineLayoutInfo, nullptr,
                                     &pipelineLayout));

    // ================================
    // Stage 10: Create the Pipeline!
    // ================================
    // Finally, assemble all the stages into the pipeline.
    VkGraphicsPipelineCreateInfo pipelineInfo{};
    pipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;

    // Programmable stages (shaders)
    pipelineInfo.stageCount = 2;
    pipelineInfo.pStages = shaderStages;

    // Fixed-function stages
    pipelineInfo.pVertexInputState = &vertexInputInfo;
    pipelineInfo.pInputAssemblyState = &inputAssembly;
    pipelineInfo.pViewportState = &viewportState;
    pipelineInfo.pRasterizationState = &rasterizer;
    pipelineInfo.pMultisampleState = &multisampling;
    pipelineInfo.pDepthStencilState = nullptr;  // No depth testing
    pipelineInfo.pColorBlendState = &colorBlending;
    pipelineInfo.pDynamicState = &dynamicState;

    pipelineInfo.layout = pipelineLayout;
    pipelineInfo.renderPass = renderPass;
    pipelineInfo.subpass = 0;  // Index of the subpass where this pipeline is used

    // These allow deriving pipelines from existing ones (optimization).
    // Not used here.
    pipelineInfo.basePipelineHandle = VK_NULL_HANDLE;
    pipelineInfo.basePipelineIndex = -1;

    VkPipeline graphicsPipeline;
    VK_CHECK(vkCreateGraphicsPipelines(device, VK_NULL_HANDLE, 1, &pipelineInfo,
                                        nullptr, &graphicsPipeline));

    std::cout << "[Engine] Graphics pipeline created" << std::endl;

    // --- Cleanup Shader Modules ---
    // The shader modules are only needed during pipeline creation.
    // The compiled shader code is now baked into the pipeline object itself.
    vkDestroyShaderModule(device, fragShaderModule, nullptr);
    vkDestroyShaderModule(device, vertShaderModule, nullptr);

    return graphicsPipeline;
}

} // namespace engine
