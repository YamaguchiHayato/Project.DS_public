#include "k2EngineLowPreCompile.h"
#include "Shader.h"
#include <stierr.h>
#include <sstream>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <atlbase.h>

namespace nsK2EngineLow {

	namespace {
		const char* g_vsShaderModelName = "vs_5_0";	//頂点シェーダーのシェーダーモデル名。
		const char* g_psShaderModelName = "ps_5_0";	//ピクセルシェーダーのシェーダモデル名。
		const char* g_csShaderModelName = "cs_5_0";	//コンピュートシェーダーのシェーダーモデル名。
		constexpr const char* CACHE_KEY_SEPARATOR = "|";	//! キャッシュキーの区切り文字。
		constexpr const char* EMPTY_KEY_PART = "";			//! nullptr 引数時の代替キー文字列。

		std::mutex g_shaderBlobCacheMutex;
		std::unordered_map<std::string, ID3DBlob*> g_shaderBlobCache;
	}
	Shader::~Shader()
	{
		Release();
	}
	void Shader::ReleaseCache()
	{
		std::lock_guard<std::mutex> lock(g_shaderBlobCacheMutex);
		for (auto& kv : g_shaderBlobCache) {
			if (kv.second != nullptr) {
				kv.second->Release();
			}
		}
		g_shaderBlobCache.clear();
	}
	void Shader::Release()
	{
		ReleaseD3D12Object(m_blob);
		m_blob = nullptr;
		ReleaseD3D12Object(m_dxcBlob);
		m_dxcBlob = nullptr;
		m_isInited = false;
	}
	void Shader::Load(const char* filePath, const char* entryFuncName, const char* shaderModel)
	{
		Release();

		const std::string cacheKey = std::string(filePath != nullptr ? filePath : EMPTY_KEY_PART)
			+ CACHE_KEY_SEPARATOR + (entryFuncName != nullptr ? entryFuncName : EMPTY_KEY_PART)
			+ CACHE_KEY_SEPARATOR + (shaderModel != nullptr ? shaderModel : EMPTY_KEY_PART);
		{
			std::lock_guard<std::mutex> lock(g_shaderBlobCacheMutex);
			auto it = g_shaderBlobCache.find(cacheKey);
			if (it != g_shaderBlobCache.end() && it->second != nullptr) {
				m_blob = it->second;
				m_blob->AddRef();
				m_isInited = true;
				return;
			}
		}

		ID3DBlob* errorBlob = nullptr;
#ifdef K2_DEBUG
		// Enable better shader debugging with the graphics debugging tools.
		UINT compileFlags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#else
		UINT compileFlags = 0;
#endif
		wchar_t wfxFilePath[256] = { L"" };
		mbstowcs(wfxFilePath, filePath, 256);

		auto hr = D3DCompileFromFile(wfxFilePath, nullptr, D3D_COMPILE_STANDARD_FILE_INCLUDE, entryFuncName, shaderModel, compileFlags, 0, &m_blob, &errorBlob);

		if (FAILED(hr)) {
			if (hr == STIERR_OBJECTNOTFOUND) {
				std::wstring errorMessage;
				errorMessage = L"指定されたfxファイルが開けませんでした。";
				errorMessage += wfxFilePath;
				MessageBoxW(nullptr, errorMessage.c_str(), L"エラー", MB_OK);
			}
			if (errorBlob) {
				static char errorMessage[10 * 1024];
				sprintf_s(errorMessage, "filePath : %ws, %s", wfxFilePath, (char*)errorBlob->GetBufferPointer());
				errorBlob->Release();
				MessageBoxA(NULL, errorMessage, "シェーダーコンパイルエラー", MB_OK);
				return;
			}
			return;
		}
		if (errorBlob) {
			errorBlob->Release();
		}
		if (m_blob != nullptr) {
			std::lock_guard<std::mutex> lock(g_shaderBlobCacheMutex);
			auto it = g_shaderBlobCache.find(cacheKey);
			if (it == g_shaderBlobCache.end()) {
				m_blob->AddRef();
				g_shaderBlobCache.emplace(cacheKey, m_blob);
			}
		}
		m_isInited = true;
	}
	void Shader::LoadPS(const char* filePath, const char* entryFuncName)
	{
		Load(filePath, entryFuncName, g_psShaderModelName);
	}
	void Shader::LoadVS(const char* filePath, const char* entryFuncName)
	{
		Load(filePath, entryFuncName, g_vsShaderModelName);
	}
	void Shader::LoadCS(const char* filePath, const char* entryFuncName)
	{
		Load(filePath, entryFuncName, g_csShaderModelName);
	}
	void Shader::LoadRaytracing(const wchar_t* filePath)
	{
		std::ifstream shaderFile(filePath);
		if (shaderFile.good() == false) {
			std::wstring errormessage = L"シェーダーファイルのオープンに失敗しました。\n";
			errormessage += filePath;
			MessageBoxW(nullptr, errormessage.c_str(), L"エラー", MB_OK);
			std::abort();
		}

		std::stringstream strStream;
		strStream << shaderFile.rdbuf();
		std::string shader = strStream.str();
		//シェーダーのテキストファイルから、BLOBを作成する。
		CComPtr<IDxcLibrary> dxclib;
		auto hr = DxcCreateInstance(CLSID_DxcLibrary, IID_PPV_ARGS(&dxclib));
		if (FAILED(hr)) {
			MessageBox(nullptr, L"DXCLIBの作成に失敗しました。", L"エラー", MB_OK);
			std::abort();
		}
		CComPtr< IDxcIncludeHandler> includerHandler;
		hr = dxclib->CreateIncludeHandler(&includerHandler);
		if (FAILED(hr)) {
			MessageBox(nullptr, L"CreateIncludeHandlerに失敗しました。", L"エラー", MB_OK);
			std::abort();
		}

		//dxcコンパイラの作成。
		CComPtr<IDxcCompiler> dxcCompiler;
		hr = DxcCreateInstance(CLSID_DxcCompiler, IID_PPV_ARGS(&dxcCompiler));
		if (FAILED(hr)) {
			MessageBox(nullptr, L"dxcコンパイラの作成に失敗しました。", L"エラー", MB_OK);
			std::abort();
		}
		//ソースコードのBLOBを作成する。
		uint32_t codePage = CP_UTF8;
		CComPtr< IDxcBlobEncoding> sourceBlob;
		hr = dxclib->CreateBlobFromFile(filePath, &codePage, &sourceBlob);
		if (FAILED(hr)) {
			MessageBox(nullptr, L"シェーダーソースのBlobの作成に失敗しました。", L"エラー", MB_OK);
			std::abort();
		}

		CComPtr<IDxcIncludeHandler> dxcIncludeHandler;
		dxclib->CreateIncludeHandler(&dxcIncludeHandler);
		const wchar_t* args[] = {
			L"-I Assets\\shader",
		};
		//コンパイル。
		CComPtr<IDxcOperationResult> result;
		hr = dxcCompiler->Compile(
			sourceBlob, // pSource
			filePath, // pSourceName
			L"",		// pEntryPoint
			L"lib_6_3", // pTargetProfile
			args, 1, // pArguments, argCount
			nullptr, 0, // pDefines, defineCount
			dxcIncludeHandler, // pIncludeHandler
			&result); // ppResult
		if (SUCCEEDED(hr)) {
			result->GetStatus(&hr);
		}

		if (FAILED(hr))
		{
			if (result)
			{
				CComPtr<IDxcBlobEncoding> errorsBlob;
				hr = result->GetErrorBuffer(&errorsBlob);
				if (SUCCEEDED(hr) && errorsBlob)
				{
					std::string errormessage = "Compilation failed with errors:\n%hs\n";
					errormessage += (const char*)errorsBlob->GetBufferPointer();
					MessageBoxA(nullptr, errormessage.c_str(), "エラー", MB_OK);

				}
			}
			// Handle compilation error...
		}
		else {
			result->GetResult(&m_dxcBlob);
		}
	}
}
