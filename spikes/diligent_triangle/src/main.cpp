#include <cstdio>
#include <vector>

#include <emscripten/emscripten.h>
#include <emscripten/html5.h>

#include "RefCntAutoPtr.hpp"
#include "GraphicsTypes.h"
#include "EngineFactory.h"
#include "EngineFactoryOpenGL.h"
#include "RenderDevice.h"
#include "DeviceContext.h"
#include "SwapChain.h"
#include "PipelineState.h"
#include "Shader.h"
#include "Texture.h"
#include "ShaderResourceBinding.h"

using namespace Diligent;

namespace
{

constexpr char kTriangleVS[] = R"(
out vec3 v_color;

void main()
{
    vec2 pos[3];
    pos[0] = vec2(-0.5, -0.5);
    pos[1] = vec2( 0.0,  0.5);
    pos[2] = vec2( 0.5, -0.5);

    vec3 col[3];
    col[0] = vec3(1.0, 0.0, 0.0);
    col[1] = vec3(0.0, 1.0, 0.0);
    col[2] = vec3(0.0, 0.0, 1.0);

    gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
    v_color     = col[gl_VertexID];
}
)";

constexpr char kTrianglePS[] = R"(
in  vec3 v_color;
out vec4 out_color;

void main()
{
    out_color = vec4(v_color, 1.0);
}
)";

constexpr char kQuadVS[] = R"(
out vec2 v_uv;

void main()
{
    vec2 pos[6];
    pos[0] = vec2(-1.0, -1.0);
    pos[1] = vec2(-1.0,  1.0);
    pos[2] = vec2( 1.0,  1.0);
    pos[3] = vec2(-1.0, -1.0);
    pos[4] = vec2( 1.0,  1.0);
    pos[5] = vec2( 1.0, -1.0);

    gl_Position = vec4(pos[gl_VertexID], 0.0, 1.0);
    v_uv        = vec2(pos[gl_VertexID].x * 0.5 + 0.5,
                       0.5 - pos[gl_VertexID].y * 0.5);
}
)";

constexpr char kQuadPS[] = R"(
uniform sampler2D g_Texture;

in  vec2 v_uv;
out vec4 out_color;

void main()
{
    ivec2 size  = textureSize(g_Texture, 0);
    ivec2 texel = ivec2(v_uv * vec2(size));
    out_color   = texelFetch(g_Texture, texel, 0);
}
)";

RefCntAutoPtr<IDeviceContext>         g_context;
RefCntAutoPtr<IRenderDevice>          g_device;
RefCntAutoPtr<ISwapChain>             g_swapchain;
RefCntAutoPtr<IPipelineState>         g_triangle_pso;
RefCntAutoPtr<IPipelineState>         g_quad_pso;
RefCntAutoPtr<IShaderResourceBinding> g_quad_srb;
RefCntAutoPtr<ITextureView>           g_tex_srv;

RefCntAutoPtr<IShader> MakeShader(IRenderDevice* device, const char* source, SHADER_TYPE type, const char* name)
{
    ShaderCreateInfo ci;
    ci.SourceLanguage                  = SHADER_SOURCE_LANGUAGE_GLSL;
    ci.Desc.UseCombinedTextureSamplers = true;
    ci.Desc.ShaderType                 = type;
    ci.Desc.Name                       = name;
    ci.EntryPoint                      = "main";
    ci.Source                          = source;

    RefCntAutoPtr<IShader> shader;
    device->CreateShader(ci, &shader);
    return shader;
}

RefCntAutoPtr<IPipelineState> MakePSO(IRenderDevice*                    device,
                                      TEXTURE_FORMAT                    rtv_format,
                                      const char*                       name,
                                      IShader*                          vs,
                                      IShader*                          ps,
                                      const ShaderResourceVariableDesc* vars,
                                      Uint32                            num_vars)
{
    GraphicsPipelineStateCreateInfo ci;
    ci.PSODesc.Name                        = name;
    ci.PSODesc.PipelineType                = PIPELINE_TYPE_GRAPHICS;
    ci.PSODesc.ResourceLayout.Variables    = vars;
    ci.PSODesc.ResourceLayout.NumVariables = num_vars;

    ci.GraphicsPipeline.NumRenderTargets             = 1;
    ci.GraphicsPipeline.RTVFormats[0]                = rtv_format;
    ci.GraphicsPipeline.DSVFormat                    = TEX_FORMAT_UNKNOWN;
    ci.GraphicsPipeline.PrimitiveTopology            = PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    ci.GraphicsPipeline.RasterizerDesc.CullMode      = CULL_MODE_NONE;
    ci.GraphicsPipeline.DepthStencilDesc.DepthEnable = False;

    ci.pVS = vs;
    ci.pPS = ps;

    RefCntAutoPtr<IPipelineState> pso;
    device->CreateGraphicsPipelineState(ci, &pso);
    return pso;
}

RefCntAutoPtr<ITextureView> MakeCheckerTexture(IRenderDevice* device)
{
    constexpr Uint32 kSize = 256;
    constexpr Uint32 kCell = 32;

    std::vector<Uint8> pixels(kSize * kSize * 4);
    for (Uint32 y = 0; y < kSize; ++y)
    {
        for (Uint32 x = 0; x < kSize; ++x)
        {
            const bool odd = ((x / kCell) + (y / kCell)) & 1;
            Uint8*     p   = &pixels[(y * kSize + x) * 4];
            p[0] = odd ? 255 : 30;
            p[1] = odd ? 200 : 60;
            p[2] = odd ? 60 : 255;
            p[3] = 255;
        }
    }

    TextureDesc td;
    td.Name      = "Checker";
    td.Type      = RESOURCE_DIM_TEX_2D;
    td.Width     = kSize;
    td.Height    = kSize;
    td.MipLevels = 1;
    td.Format    = TEX_FORMAT_RGBA8_UNORM_SRGB;
    td.Usage     = USAGE_IMMUTABLE;
    td.BindFlags = BIND_SHADER_RESOURCE;

    TextureSubResData sub{pixels.data(), static_cast<Uint64>(kSize * 4)};
    TextureData       init{&sub, 1};

    RefCntAutoPtr<ITexture> texture;
    device->CreateTexture(td, &init, &texture);
    if (!texture)
    {
        return RefCntAutoPtr<ITextureView>{};
    }
    return RefCntAutoPtr<ITextureView>{texture->GetDefaultView(TEXTURE_VIEW_SHADER_RESOURCE)};
}

bool InitDiligent()
{
    EngineGLCreateInfo engine_ci;
    // Селектор канваса: id="canvas" из shell.html. Проверьте, какую строку передаёт NativeAppBase в OnWindowCreated.
    engine_ci.Window                       = NativeWindow{"#canvas"};
    engine_ci.WebGLAttribs.Alpha           = false;
    engine_ci.WebGLAttribs.PowerPreference = WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;

    SwapChainDesc sc_desc;
    sc_desc.DepthBufferFormat = TEX_FORMAT_UNKNOWN;

    IDeviceContext* immediate_ctx = nullptr;
    auto*           factory       = GetEngineFactoryOpenGL();
    factory->CreateDeviceAndSwapChainGL(engine_ci, &g_device, &immediate_ctx, sc_desc, &g_swapchain);
    g_context.Attach(immediate_ctx);

    if (!g_device || !g_context || !g_swapchain)
    {
        std::printf("CreateDeviceAndSwapChainGL failed\n");
        return false;
    }

    const TEXTURE_FORMAT rtv_format = g_swapchain->GetDesc().ColorBufferFormat;

    RefCntAutoPtr<IShader> tri_vs = MakeShader(g_device, kTriangleVS, SHADER_TYPE_VERTEX, "Triangle VS");
    RefCntAutoPtr<IShader> tri_ps = MakeShader(g_device, kTrianglePS, SHADER_TYPE_PIXEL, "Triangle PS");
    g_triangle_pso                = MakePSO(g_device, rtv_format, "Triangle PSO", tri_vs, tri_ps, nullptr, 0);

    RefCntAutoPtr<IShader> quad_vs = MakeShader(g_device, kQuadVS, SHADER_TYPE_VERTEX, "Quad VS");
    RefCntAutoPtr<IShader> quad_ps = MakeShader(g_device, kQuadPS, SHADER_TYPE_PIXEL, "Quad PS");

    const ShaderResourceVariableDesc vars[] = {
        {SHADER_TYPE_PIXEL, "g_Texture", SHADER_RESOURCE_VARIABLE_TYPE_MUTABLE},
    };
    g_quad_pso = MakePSO(g_device, rtv_format, "Quad PSO", quad_vs, quad_ps, vars, 1);

    g_tex_srv = MakeCheckerTexture(g_device);

    if (!g_triangle_pso || !g_quad_pso || !g_tex_srv)
    {
        std::printf("Pipeline or texture creation failed\n");
        return false;
    }

    g_quad_pso->CreateShaderResourceBinding(&g_quad_srb, true);
    g_quad_srb->GetVariableByName(SHADER_TYPE_PIXEL, "g_Texture")->Set(g_tex_srv);
    return true;
}

void RenderFrame()
{
    const SwapChainDesc& desc = g_swapchain->GetDesc();
    const float          W    = static_cast<float>(desc.Width);
    const float          H    = static_cast<float>(desc.Height);

    ITextureView* rtv = g_swapchain->GetCurrentBackBufferRTV();
    g_context->SetRenderTargets(1, &rtv, nullptr, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

    const float clear[] = {0.12f, 0.12f, 0.16f, 1.0f};
    g_context->ClearRenderTarget(rtv, clear, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);

    // Левая половина: треугольник.
    Viewport left{0.f, 0.f, W * 0.5f, H, 0.f, 1.f};
    g_context->SetViewports(1, &left, desc.Width, desc.Height);
    g_context->SetPipelineState(g_triangle_pso);
    DrawAttribs tri;
    tri.NumVertices = 3;
    g_context->Draw(tri);

    // Правая половина: текстурированный квад.
    Viewport right{W * 0.5f, 0.f, W * 0.5f, H, 0.f, 1.f};
    g_context->SetViewports(1, &right, desc.Width, desc.Height);
    g_context->SetPipelineState(g_quad_pso);
    g_context->CommitShaderResources(g_quad_srb, RESOURCE_STATE_TRANSITION_MODE_TRANSITION);
    DrawAttribs quad;
    quad.NumVertices = 6;
    g_context->Draw(quad);

    g_swapchain->Present(1);
}

} // namespace

int main()
{
    emscripten_set_canvas_element_size("#canvas", 800, 600);
    if (!InitDiligent())
    {
        return 1;
    }
    std::printf("Diligent initialized\n");
    emscripten_set_main_loop(RenderFrame, 0, 1);
    return 0;
}
