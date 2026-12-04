#pragma once

namespace nsApp
{
	namespace nsSystem
	{
		namespace nsShaderCompile
		{
			/**
			 * @file    ShaderCompileTask.h
			 * @brief   起動時シェーダー事前コンパイルの1タスク分の定義。
			 * @details UI は持たない。ShaderCompileRunner が配列として保持し、毎フレーム1件ずつ実行する。
			 * @author  Yamaguchi Hayato
			 * @date    2026/12/04: 新規作成日。
			 */
			struct ShaderCompileTask
			{
				const char* fxPath = nullptr;	//! コンパイル対象の .fx ファイルパス。
				const char* entry = nullptr;	//! 頂点／ピクセルシェーダーのエントリ関数名。
				bool isVS = true;				//! true なら LoadVS、false なら LoadPS を呼ぶ。
			};
		}
	}
}