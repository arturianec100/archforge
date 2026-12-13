#include "Common/interface/RefCntAutoPtr.hpp"
#include "Graphics/GraphicsEngine/interface/Buffer.h"
#include "Graphics/GraphicsEngine/interface/DeviceContext.h"
#include "Graphics/GraphicsEngine/interface/PipelineState.h"
#include "Graphics/GraphicsEngine/interface/RenderDevice.h"
#include "Graphics/GraphicsEngine/interface/Shader.h"
#include "Graphics/GraphicsEngine/interface/Texture.h"
#include "Graphics/GraphicsEngineOpenGL/interface/EngineFactoryOpenGL.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3_image/SDL_image.h>

#include <array>
#include <cstdio>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

using namespace Diligent;

namespace {

constexpr const char* kTriangleVS = R"(
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec3 in_color;
out vec3 v_color;

void main()
{
    gl_Position = vec4(in_pos, 1.0);
    v_color = in_color;
}
)";

constexpr const char* kTrianglePS = R"(
in vec3 v_color;
out vec4 out_color;

void main()
{
    out_color = vec4(v_color, 1.0);
}
)";

constexpr const char* kQuadVS = R"(
layout(location = 0) in vec3 in_pos;
layout(location = 1) in vec2 in_uv;
out vec2 v_uv;

void main()
{
    gl_Position = vec4(in_pos, 1.0);
    v_uv = in_uv;
}
)";

constexpr const char* kQuadPS = R"(
in vec2 v_uv;
out vec4 out_color;
uniform sampler2D g_Texture;

void main()
{
    out_color = texture(g_Texture, v_uv);
}
)";

struct TriangleVertex {
    float pos[3];
    float color[3];
};

struct QuadVertex {
    float pos[3];
    float uv[2];
};

struct App {
    SDL_Window* window = nullptr;
    SDL_GLContext gl_context = nullptr;
    RefCntAutoPtr<IRenderDevice> device;
    RefCntAutoPtr<IDeviceContext> context;
    RefCntAutoPtr<IBuffer> triangle_vb;
    RefCntAutoPtr<IBuffer> quad_vb;
    RefCntAutoPtr<IPipelineState> triangle_pso;
    RefCntAutoPtr<IPipelineState> quad_pso;
    RefCntAutoPtr<IShaderResourceBinding> quad_srb;
    bool first_frame = true;
    bool done = false;
    Uint64 start_ticks = 0;
};

bool create_shader(App& app,
                   const char* source,
                   SHADER_TYPE type,
                   const char* name,
                   RefCntAutoPtr<IShader>& shader) {
    ShaderCreateInfo shader_ci;
    shader_ci.SourceLanguage = SHADER_SOURCE_LANGUAGE_GLSL;
    shader_ci.Desc.UseCombinedTextureSamplers = true;
    shader_ci.Desc.ShaderType = type;
    shader_ci.Desc.Name = name;
    shader_ci.EntryPoint = "main";
    shader_ci.Source = source;
    app.device->CreateShader(shader_ci, &shader);
    return shader != nullptr;
}

RefCntAutoPtr<IBuffer>
create_vertex_buffer(App& app, const void* data, size_t size, const char* name) {
    BufferDesc desc;
    desc.Name = name;
    desc.Usage = USAGE_IMMUTABLE;
    desc.BindFlags = BIND_VERTEX_BUFFER;
    desc.Size = size;
    BufferData buf_data;
    buf_data.pData = data;
    buf_data.DataSize = size;
    RefCntAutoPtr<IBuffer> buffer;
    app.device->CreateBuffer(desc, &buf_data, &buffer);
    return buffer;
}

bool create_triangle(App& app) {
    RefCntAutoPtr<IShader> vs;
    RefCntAutoPtr<IShader> ps;
    if (!create_shader(app, kTriangleVS, SHADER_TYPE_VERTEX, "triangle VS", vs) ||
        !create_shader(app, kTrianglePS, SHADER_TYPE_PIXEL, "triangle PS", ps)) {
        return false;
    }

    GraphicsPipelineStateCreateInfo pso_ci;
    pso_ci.PSODesc.Name = "triangle PSO";
    pso_ci.GraphicsPipeline.NumRenderTargets = 1;
    pso_ci.GraphicsPipeline.RTVFormats[0] = TEX_FORMAT_RGBA8_UNORM;
    pso_ci.GraphicsPipeline.PrimitiveTopology = PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    pso_ci.GraphicsPipeline.RasterizerDesc.CullMode = CULL_MODE_NONE;
    pso_ci.GraphicsPipeline.DepthStencilDesc.DepthEnable = False;

    const LayoutElement layout[] = {
        LayoutElement{0, 0, 3, VT_FLOAT32, False},
        LayoutElement{1, 0, 3, VT_FLOAT32, False},
    };
    pso_ci.GraphicsPipeline.InputLayout.LayoutElements = layout;
    pso_ci.GraphicsPipeline.InputLayout.NumElements = 2;
    pso_ci.pVS = vs;
    pso_ci.pPS = ps;
    app.device->CreateGraphicsPipelineState(pso_ci, &app.triangle_pso);

    constexpr std::array<TriangleVertex, 3> vertices = {{
        {{-0.85f, -0.5f, 0.0f}, {1.0f, 0.2f, 0.2f}},
        {{-0.15f, -0.5f, 0.0f}, {0.2f, 1.0f, 0.2f}},
        {{-0.50f, 0.5f, 0.0f}, {0.2f, 0.4f, 1.0f}},
    }};
    app.triangle_vb = create_vertex_buffer(app, vertices.data(), sizeof(vertices), "triangle VB");
    return app.triangle_pso != nullptr && app.triangle_vb != nullptr;
}

bool create_quad(App& app) {
    RefCntAutoPtr<IShader> vs;
    RefCntAutoPtr<IShader> ps;
    if (!create_shader(app, kQuadVS, SHADER_TYPE_VERTEX, "quad VS", vs) ||
        !create_shader(app, kQuadPS, SHADER_TYPE_PIXEL, "quad PS", ps)) {
        return false;
    }

    GraphicsPipelineStateCreateInfo pso_ci;
    pso_ci.PSODesc.Name = "quad PSO";
    pso_ci.GraphicsPipeline.NumRenderTargets = 1;
    pso_ci.GraphicsPipeline.RTVFormats[0] = TEX_FORMAT_RGBA8_UNORM;
    pso_ci.GraphicsPipeline.PrimitiveTopology = PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    pso_ci.GraphicsPipeline.RasterizerDesc.CullMode = CULL_MODE_NONE;
    pso_ci.GraphicsPipeline.DepthStencilDesc.DepthEnable = False;

    const LayoutElement layout[] = {
        LayoutElement{0, 0, 3, VT_FLOAT32, False},
        LayoutElement{1, 0, 2, VT_FLOAT32, False},
    };
    pso_ci.GraphicsPipeline.InputLayout.LayoutElements = layout;
    pso_ci.GraphicsPipeline.InputLayout.NumElements = 2;

    const ShaderResourceVariableDesc vars[] = {
        {SHADER_TYPE_PIXEL, "g_Texture", SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE},
    };
    pso_ci.PSODesc.ResourceLayout.Variables = vars;
    pso_ci.PSODesc.ResourceLayout.NumVariables = 1;

    const SamplerDesc sampler_desc{
        FILTER_TYPE_LINEAR,
        FILTER_TYPE_LINEAR,
        FILTER_TYPE_LINEAR,
        TEXTURE_ADDRESS_CLAMP,
        TEXTURE_ADDRESS_CLAMP,
        TEXTURE_ADDRESS_CLAMP,
    };
    const ImmutableSamplerDesc samplers[] = {
        {SHADER_TYPE_PIXEL, "g_Texture", sampler_desc},
    };
    pso_ci.PSODesc.ResourceLayout.ImmutableSamplers = samplers;
    pso_ci.PSODesc.ResourceLayout.NumImmutableSamplers = 1;

    pso_ci.pVS = vs;
    pso_ci.pPS = ps;
    app.device->CreateGraphicsPipelineState(pso_ci, &app.quad_pso);
    if (!app.quad_pso) {
        return false;
    }

    constexpr std::array<QuadVertex, 6> vertices = {{
        {{0.10f, -0.50f, 0.0f}, {0.0f, 1.0f}},
        {{0.90f, -0.50f, 0.0f}, {1.0f, 1.0f}},
        {{0.90f, 0.50f, 0.0f}, {1.0f, 0.0f}},
        {{0.10f, -0.50f, 0.0f}, {0.0f, 1.0f}},
        {{0.90f, 0.50f, 0.0f}, {1.0f, 0.0f}},
        {{0.10f, 0.50f, 0.0f}, {0.0f, 0.0f}},
    }};
    app.quad_vb = create_vertex_buffer(app, vertices.data(), sizeof(vertices), "quad VB");

    SDL_Surface* surface = IMG_Load("assets/texture.png");
    if (surface == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "IMG_Load: %s", SDL_GetError());
        return false;
    }
    SDL_Surface* rgba = SDL_ConvertSurface(surface, SDL_PIXELFORMAT_RGBA32);
    SDL_DestroySurface(surface);
    if (rgba == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_ConvertSurface: %s", SDL_GetError());
        return false;
    }

    TextureDesc tex_desc;
    tex_desc.Name = "texture.png";
    tex_desc.Type = RESOURCE_DIM_TEX_2D;
    tex_desc.Width = static_cast<Uint32>(rgba->w);
    tex_desc.Height = static_cast<Uint32>(rgba->h);
    tex_desc.Format = TEX_FORMAT_RGBA8_UNORM;
    tex_desc.BindFlags = BIND_SHADER_RESOURCE;
    tex_desc.Usage = USAGE_IMMUTABLE;
    tex_desc.MipLevels = 1;
    TextureSubResData subres{rgba->pixels, static_cast<Uint64>(rgba->pitch), 0};
    TextureData tex_data{&subres, 1};
    RefCntAutoPtr<ITexture> texture;
    app.device->CreateTexture(tex_desc, &tex_data, &texture);
    SDL_DestroySurface(rgba);
    if (!texture) {
        return false;
    }

    app.quad_pso->CreateShaderResourceBinding(&app.quad_srb, true);
    if (!app.quad_srb) {
        return false;
    }
    app.quad_srb->GetVariableByName(SHADER_TYPE_PIXEL, "g_Texture")
        ->Set(texture->GetDefaultView(TEXTURE_VIEW_SHADER_RESOURCE));
    return app.quad_vb != nullptr;
}

bool init(App& app) {
    app.start_ticks = SDL_GetTicks();
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_Init: %s", SDL_GetError());
        return false;
    }

#ifdef __EMSCRIPTEN__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#endif
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);

    app.window = SDL_CreateWindow("Diligent triangle spike", 800, 600, SDL_WINDOW_OPENGL);
    if (app.window == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL_CreateWindow: %s", SDL_GetError());
        return false;
    }
    app.gl_context = SDL_GL_CreateContext(app.window);
    if (app.gl_context == nullptr || !SDL_GL_MakeCurrent(app.window, app.gl_context)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "SDL GL context: %s", SDL_GetError());
        return false;
    }

    EngineGLCreateInfo engine_ci;
    auto* factory = GetEngineFactoryOpenGL();
    factory->AttachToActiveGLContext(engine_ci, &app.device, &app.context);
    if (!app.device || !app.context) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "AttachToActiveGLContext failed");
        return false;
    }
    SDL_Log("Diligent device type: %d", static_cast<int>(app.device->GetDeviceInfo().Type));
    return create_triangle(app) && create_quad(app);
}

void render_frame(void* user_data) {
    auto& app = *static_cast<App*>(user_data);
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_EVENT_QUIT) {
            app.done = true;
        }
    }

    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(app.window, &width, &height);
    if (width <= 0 || height <= 0) {
        return;
    }

    GLint fb = -1;
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
    SDL_Log("GL_FRAMEBUFFER_BINDING after init: %d", fb);// 0 — это default framebuffer

    glViewport(0, 0, width, height);
    constexpr float clear_color[] = {0.12f, 0.12f, 0.16f, 1.0f};
    glClearColor(clear_color[0], clear_color[1], clear_color[2], clear_color[3]);
    glClear(GL_COLOR_BUFFER_BIT);

    // Left half: coloured triangle.
    const Uint64 offset = 0;
    IBuffer* buffers[] = {app.triangle_vb};
    app.context->SetVertexBuffers(0,
                                  1,
                                  buffers,
                                  &offset,
                                  RESOURCE_STATE_TRANSITION_MODE_TRANSITION,
                                  SET_VERTEX_BUFFERS_FLAG_RESET);
    app.context->SetPipelineState(app.triangle_pso);
    Viewport viewport{
        0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height), 0.0f, 1.0f};
    app.context->SetViewports(
        1, &viewport, static_cast<Uint32>(width), static_cast<Uint32>(height));
    DrawAttribs triangle_draw;
    triangle_draw.NumVertices = 3;
    app.context->Draw(triangle_draw);

    // Right half: textured quad.
    IBuffer* quad_buffers[] = {app.quad_vb};
    app.context->SetVertexBuffers(0,
                                  1,
                                  quad_buffers,
                                  &offset,
                                  RESOURCE_STATE_TRANSITION_MODE_TRANSITION,
                                  SET_VERTEX_BUFFERS_FLAG_RESET);
    app.context->SetPipelineState(app.quad_pso);
    app.context->CommitShaderResources(app.quad_srb, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    DrawAttribs quad_draw;
    quad_draw.NumVertices = 6;
    app.context->Draw(quad_draw);

    app.context->Flush();
    SDL_GL_SwapWindow(app.window);

    if (app.first_frame) {
        app.first_frame = false;
#ifdef __EMSCRIPTEN__
        EM_ASM({
            console.log('[spike] first frame ms from module start: ' +
                        (performance.now() - globalThis.spikeStart).toFixed(1));
        });
#else
        SDL_Log("First frame rendered in %llu ms",
                static_cast<unsigned long long>(SDL_GetTicks() - app.start_ticks));
#endif
    }
}

}// namespace

int main(int argc, char** argv) {
    (void)argc;
    (void)argv;
    SDL_Log("SDL_Log mark 2");
    App app;
    if (!init(app)) {
        return 1;
    }

#ifdef __EMSCRIPTEN__
    emscripten_set_main_loop_arg(render_frame, &app, 0, 1);
#else
    SDL_Log("Native spike running; close the window to quit");
    while (!app.done) {
        render_frame(&app);
    }
    app.context->Flush();
    SDL_GL_DestroyContext(app.gl_context);
    SDL_DestroyWindow(app.window);
    SDL_Quit();
#endif
    return 0;
}
