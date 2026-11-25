#include "k2EngineLowPreCompile.h"
#include "StageLightRender.h"
#include "graphics/VertexBuffer.h"
#include "graphics/IndexBuffer.h"
#include "graphics/ConstantBuffer.h"
#include "graphics/StructuredBuffer.h"
#include "graphics/RootSignature.h"
#include "graphics/PipelineState.h"

using namespace nsK2EngineLow;
using namespace DirectX;

namespace
{
    template<class T> void SafeDelP(T*& p) { if (p) { delete p; p = nullptr; } }

    const int CONE_SEGMENTS = 24;   // ビームの円錐の周の分割数
    const int CONE_RINGS = 16;      // ビームの円錐の長さ方向の分割数（明るさの減り方をなめらかにする）

    // 事前にコンパイルしたシェーダー（.cso）を読む
    struct ShaderCode
    {
        std::vector<uint8_t> data;
        D3D12_SHADER_BYTECODE code{};
    };
    ShaderCode LoadCso(const wchar_t* path)
    {
        ShaderCode r;
        FILE* fp = nullptr;
        if (_wfopen_s(&fp, path, L"rb") != 0 || !fp) return r;
        fseek(fp, 0, SEEK_END);
        const long size = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        r.data.resize(size);
        fread(r.data.data(), 1, size, fp);
        fclose(fp);
        r.code = { r.data.data(), (SIZE_T)size };
        return r;
    }
}

StageLightRender::~StageLightRender()
{
    Destroy();
}

bool StageLightRender::Init(int maxBeams, DXGI_FORMAT rtvFmt, DXGI_FORMAT dsvFmt)
{
    Destroy();
    if (maxBeams <= 0) return false;

    // ルートシグネチャ（標準：CBVテーブル＋SRVテーブル＋サンプラ）
    m_rootSig = new RootSignature();
    if (!m_rootSig->Init(D3D12_FILTER_MIN_MAG_MIP_LINEAR,
        D3D12_TEXTURE_ADDRESS_MODE_WRAP,
        D3D12_TEXTURE_ADDRESS_MODE_WRAP,
        D3D12_TEXTURE_ADDRESS_MODE_WRAP)) {
        OutputDebugStringA("[StageLightRender] RootSignature init failed.\n");
        Destroy();
        return false;
    }
    if (!BuildPipelineStates(rtvFmt, dsvFmt)) {
        Destroy();
        return false;
    }
    BuildMeshes();

    // ビームの一覧。最大本数ぶん確保し、使わない所は明るさ0にしておく
    m_beams.assign(maxBeams, Beam());
    for (auto& beam : m_beams) beam.color.w = 0.0f;
    m_beamCount = 0;
    m_beamSB = std::make_unique<StructuredBuffer>();
    m_beamSB->Init(sizeof(Beam), maxBeams, m_beams.data());

    // 特効の発生源の一覧。使わない所は粒の数0にしておく
    m_emitters.assign(MAX_EMITTERS, Emitter());
    for (auto& emitter : m_emitters) emitter.params.y = 0.0f;
    m_emitterCount = 0;
    m_emitterSB = std::make_unique<StructuredBuffer>();
    m_emitterSB->Init(sizeof(Emitter), MAX_EMITTERS, m_emitters.data());

    // 描くものごとに定数とディスクリプタヒープを用意する（b0：定数、t0：ビーム、t1：特効の発生源）
    for (int i = 0; i < DRAW_NUM; i++) {
        m_cb[i] = new ConstantBuffer();
        m_cb[i]->Init(sizeof(GlobalCB));
        m_descHeap[i].ResizeConstantBuffer(1);
        m_descHeap[i].ResizeShaderResource(2);
        m_descHeap[i].RegistConstantBuffer(0, *m_cb[i]);
        m_descHeap[i].RegistShaderResource(0, *m_beamSB);
        m_descHeap[i].RegistShaderResource(1, *m_emitterSB);
        m_descHeap[i].Commit();
    }
    return true;
}

void StageLightRender::SetEmitters(const std::vector<Emitter>& emitters)
{
    if (m_emitters.empty()) return;

    // 渡された数ぶんを前に詰めて写し、残りは粒の数0で埋める
    m_emitterCount = (int)(std::min)(emitters.size(), m_emitters.size());
    for (int i = 0; i < (int)m_emitters.size(); i++) {
        if (i < m_emitterCount) {
            m_emitters[i] = emitters[i];
            m_emitters[i].params.y = (std::min)(m_emitters[i].params.y, (float)PARTICLES_PER_EMITTER);
        }
        else {
            m_emitters[i].params.y = 0.0f;
        }
    }
}

void StageLightRender::SetBeams(const std::vector<Beam>& beams)
{
    if (m_beams.empty()) return;

    // 渡された本数ぶんを写し、残りは明るさ0で埋める
    m_beamCount = (int)(std::min)(beams.size(), m_beams.size());
    for (int i = 0; i < (int)m_beams.size(); i++) {
        if (i < m_beamCount) {
            m_beams[i] = beams[i];
        }
        else {
            m_beams[i].color.w = 0.0f;
        }
    }
}

bool StageLightRender::BuildPipelineStates(DXGI_FORMAT rtvFmt, DXGI_FORMAT dsvFmt)
{
    static D3D12_INPUT_ELEMENT_DESC layout[] = {
        { "POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
        { "TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
    };

#ifdef _DEBUG
    const ShaderCode vs = LoadCso(L"x64/Debug/StageLight_VS.cso");
    const ShaderCode ps = LoadCso(L"x64/Debug/StageLight_PS.cso");
#else
    const ShaderCode vs = LoadCso(L"x64/Release/StageLight_VS.cso");
    const ShaderCode ps = LoadCso(L"x64/Release/StageLight_PS.cso");
#endif
    if (!vs.code.pShaderBytecode || !ps.code.pShaderBytecode) {
        OutputDebugStringA("[StageLightRender] Failed to load shader CSOs.\n");
        return false;
    }

    D3D12_RASTERIZER_DESC rast = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
    rast.CullMode = D3D12_CULL_MODE_NONE;

    D3D12_GRAPHICS_PIPELINE_STATE_DESC desc = {};
    desc.pRootSignature = m_rootSig->Get();
    desc.VS = vs.code;
    desc.PS = ps.code;
    desc.InputLayout = { layout, _countof(layout) };
    desc.RasterizerState = rast;
    desc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    desc.NumRenderTargets = 2; // メインRTはMRT（色＋速度）
    desc.RTVFormats[0] = rtvFmt;
    desc.RTVFormats[1] = DXGI_FORMAT_R16G16B16A16_FLOAT;
    desc.DSVFormat = dsvFmt;
    desc.SampleMask = UINT_MAX;
    desc.SampleDesc.Count = 1;

    auto build = [&](PipelineState*& out) {
        out = new PipelineState();
        out->Init(desc);
        if (!out->Get()) {
            OutputDebugStringA("[StageLightRender] PipelineState build failed.\n");
            SafeDelP(out);
            return false;
        }
        return true;
    };

    // 不透明（背景・床）：合成しない
    D3D12_BLEND_DESC opaque = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
    desc.BlendState = opaque;

    // 背景：何も描かれていない所（深度がいちばん奥のまま）にだけ出す。深度は書かない
    D3D12_DEPTH_STENCIL_DESC backdropDepth = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    backdropDepth.DepthFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    backdropDepth.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    desc.DepthStencilState = backdropDepth;
    if (!build(m_psoBackdrop)) return false;

    // 床：ふつうの不透明なものとして深度を書く（踊り手の足もとは踊り手が前に出る）
    desc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    if (!build(m_psoFloor)) return false;

    // 光るもの：加算合成。深度は見るが書かない（踊り手の後ろの光は隠れ、光どうしは重なって足される）
    D3D12_BLEND_DESC add = {};
    for (int i = 0; i < 2; i++) {
        auto& rt = add.RenderTarget[i];
        rt.BlendEnable = TRUE;
        rt.SrcBlend = D3D12_BLEND_ONE;
        rt.DestBlend = D3D12_BLEND_ONE;
        rt.BlendOp = D3D12_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D12_BLEND_ONE;
        rt.DestBlendAlpha = D3D12_BLEND_ONE;
        rt.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        rt.LogicOp = D3D12_LOGIC_OP_NOOP;
        rt.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    }
    desc.BlendState = add;
    D3D12_DEPTH_STENCIL_DESC addDepth = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
    addDepth.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
    desc.DepthStencilState = addDepth;
    return build(m_psoAdd);
}

void StageLightRender::BuildMeshes()
{
    // 四角形（4頂点・6インデックス）。localPos x:-0.5..0.5, y:0..1
    const MeshVertex quad[4] = {
        { {-0.5f, 0.0f}, {0.0f, 0.0f} },
        { { 0.5f, 0.0f}, {1.0f, 0.0f} },
        { { 0.5f, 1.0f}, {1.0f, 1.0f} },
        { {-0.5f, 1.0f}, {0.0f, 1.0f} },
    };
    const uint16_t quadIndices[6] = { 0, 2, 1, 0, 3, 2 };
    m_quadVB = new VertexBuffer();
    m_quadVB->Init(sizeof(quad), sizeof(MeshVertex));
    m_quadVB->Copy((void*)quad);
    m_quadIB = new IndexBuffer();
    m_quadIB->Init(sizeof(quadIndices), sizeof(uint16_t));
    m_quadIB->Copy((uint16_t*)quadIndices);

    // 円錐。localPos x: 周の位置 0..1, y: 根元→先 0..1（実際の形は頂点シェーダーでビームごとに作る）
    std::vector<MeshVertex> cone;
    for (int ring = 0; ring <= CONE_RINGS; ring++) {
        for (int seg = 0; seg <= CONE_SEGMENTS; seg++) {
            const float u = (float)seg / CONE_SEGMENTS;
            const float v = (float)ring / CONE_RINGS;
            cone.push_back({ { u, v }, { u, v } });
        }
    }
    std::vector<uint16_t> coneIndices;
    const int stride = CONE_SEGMENTS + 1;
    for (int ring = 0; ring < CONE_RINGS; ring++) {
        for (int seg = 0; seg < CONE_SEGMENTS; seg++) {
            const uint16_t a = (uint16_t)(ring * stride + seg);
            const uint16_t b = (uint16_t)(a + 1);
            const uint16_t c = (uint16_t)(a + stride);
            const uint16_t d = (uint16_t)(c + 1);
            coneIndices.insert(coneIndices.end(), { a, c, b, b, c, d });
        }
    }
    m_coneVB = new VertexBuffer();
    m_coneVB->Init((int)(cone.size() * sizeof(MeshVertex)), sizeof(MeshVertex));
    m_coneVB->Copy(cone.data());
    m_coneIB = new IndexBuffer();
    m_coneIB->Init((int)(coneIndices.size() * sizeof(uint16_t)), sizeof(uint16_t));
    m_coneIB->Copy(coneIndices.data());
    m_coneIndexCount = (int)coneIndices.size();
}

void StageLightRender::DrawOne(RenderContext& rc, EnDraw draw, const GlobalCB& base, PipelineState& pso, bool isCone, int instanceCount)
{
    if (instanceCount <= 0) return;

    GlobalCB cb = base;
    cb.mode = XMFLOAT4((float)draw, 0.0f, 0.0f, 0.0f);
    m_cb[draw]->CopyToVRAM(&cb);

    rc.SetPipelineState(pso);
    rc.SetVertexBuffer(isCone ? *m_coneVB : *m_quadVB);
    rc.SetIndexBuffer(isCone ? *m_coneIB : *m_quadIB);
    rc.SetDescriptorHeap(m_descHeap[draw]);
    rc.DrawIndexedInstanced(isCone ? m_coneIndexCount : 6, instanceCount);
}

void StageLightRender::Draw(RenderContext& rc)
{
    if (!IsValid()) return;

    // このフレームのビームと特効を GPU へ送る（毎フレーム、今のフレームが使う側を書き換える）
    m_beamSB->Update(m_beams.data());
    m_emitterSB->Update(m_emitters.data());

    // 共通の定数（viewProj はPMXと同じく転置して渡す）
    GlobalCB cb{};
    XMStoreFloat4x4(&cb.viewProj, XMMatrixTranspose(g_camera3D->GetViewProjectionMatrix()));
    const Vector3 camPos = g_camera3D->GetPosition();
    Vector3 forward = g_camera3D->GetTarget() - camPos;
    forward.Normalize();
    Vector3 right = Cross(Vector3(0.0f, 1.0f, 0.0f), forward);
    right.Normalize();
    Vector3 up = Cross(forward, right);
    up.Normalize();
    cb.camPos = XMFLOAT4(camPos.x, camPos.y, camPos.z, m_time);
    cb.camRight = XMFLOAT4(right.x, right.y, right.z, 0.0f);
    cb.camUp = XMFLOAT4(up.x, up.y, up.z, 0.0f);
    const Settings& s = m_settings;
    cb.floorRect = s.floorRect;
    cb.floorParams = XMFLOAT4(s.floorY, s.edgeWidth, s.poolIntensity, s.hazeDensity);
    cb.wallRect = s.wallRect;
    cb.wallParams = XMFLOAT4(s.wallZ, s.wallIntensity, s.wallSpeed, s.wallCellSize);

    rc.SetRootSignature(*m_rootSig);
    rc.SetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

    // 1. 背景（踊り手のいない所だけ）
    cb.colorA = s.backdropTop;
    cb.colorB = s.backdropBottom;
    if (s.drawBackdrop)
        DrawOne(rc, DRAW_BACKDROP, cb, *m_psoBackdrop, false, 1);

    // 2. 床
    cb.colorA = s.floorColor;
    cb.colorB = s.edgeColor;
    if (s.drawFloor)
        DrawOne(rc, DRAW_FLOOR, cb, *m_psoFloor, false, 1);

    // 3. 奥の LED ウォール（踊り手に隠れる）
    if (s.drawWall) {
        cb.colorA = s.wallColorA;
        cb.colorB = s.wallColorB;
        DrawOne(rc, DRAW_WALL, cb, *m_psoAdd, false, 1);
    }

    // 4〜7. 光の輪・ビーム・レーザー・光の玉（同じビームの一覧から。種類の違うものはシェーダーで潰す）
    DrawOne(rc, DRAW_POOL, cb, *m_psoAdd, false, m_beamCount);
    DrawOne(rc, DRAW_BEAM, cb, *m_psoAdd, true, m_beamCount);
    DrawOne(rc, DRAW_LASER, cb, *m_psoAdd, false, m_beamCount);
    DrawOne(rc, DRAW_HEAD, cb, *m_psoAdd, false, m_beamCount);

    // 8. 特効の粒（発生源ごとに PARTICLES_PER_EMITTER 個ぶんのインスタンス。使わない粒はシェーダーで潰す）
    DrawOne(rc, DRAW_PARTICLE, cb, *m_psoAdd, false, m_emitterCount * PARTICLES_PER_EMITTER);
}

void StageLightRender::Destroy()
{
    SafeDelP(m_quadVB);
    SafeDelP(m_quadIB);
    SafeDelP(m_coneVB);
    SafeDelP(m_coneIB);
    for (auto& cb : m_cb) SafeDelP(cb);
    SafeDelP(m_psoBackdrop);
    SafeDelP(m_psoFloor);
    SafeDelP(m_psoAdd);
    SafeDelP(m_rootSig);
    m_beamSB.reset();
    m_beams.clear();
    m_beamCount = 0;
    m_emitterSB.reset();
    m_emitters.clear();
    m_emitterCount = 0;
}
