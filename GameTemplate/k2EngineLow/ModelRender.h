#pragma once

#include "RenderingEngine.h"
namespace nsK2EngineLow {
	class ModelRender:public IRender
	{
	public:
		// 拡張。

		/// <summary>
		/// </summary>
		struct EnModelExpandCB
		{
			SceneLight light; //!  フレームごとのライトを管理。
			float modelAlpha = 1.0f; //!  モデルのアルファ値。
			float rimStrength = 0.0f; //! 視線に対するリムライトの強さ(0で無効)。SetRimLight で決める。
			float rimPower = 2.0f; //! リムライトの絞り(大きいほど縁の細いところだけが光る)。
			float rimPadding = 0.0f; //! 定数バッファ整列用（中身は使わない）。

			//! 屋内ボリューム(model.fx の定数バッファと同じ並びにすること)。
			//! 中身は RefreshLight がシーン全体の設定から毎フレーム写すので、ここへ直接書かない。
			IndoorVolume indoorVolumes[kIndoorVolumeMax];	//! 箱の一覧。
			int indoorVolumeCount = 0;						//! 実際に使っている数。
			float indoorCountPadding[3] = {};				//! 定数バッファ整列用（中身は使わない）。

			float rimColor[3] = { 1.0f, 1.0f, 1.0f };		//! リムライトの色。
			float rimColorPadding = 0.0f;					//! 定数バッファ整列用（中身は使わない）。
		};


		/// <summary>
		/// 通常描画用の初期化
		/// </summary>
		/// <param name="filePath">ファイルパス</param>
		/// <param name="animationClips">アニメーションクリップ</param>
		/// <param name="numAnimationClips">アニメーションクリップの数</param>
		/// <param name="enModelUpAxis">モデルの上方向</param>
		/// <param name="shadowCast">trueなら影を描画する</param>
		/// <param name="Shadowdrop">trueなら影を受ける</param>
		void Init(const char* filePath,
			AnimationClip* animationClips = nullptr,
			int numAnimationCrips = 0,
			EnModelUpAxis enModelUpAxis = enModelUpAxisZ,
			bool shadowCast = false,
			bool shadowdrop = false
		);
		
		void InitShadowCasterDrawing(const char* filePath, EnModelUpAxis enModelUpAxis);
		void InitSkyCubeModel(ModelInitData& initData);

		void InitModel(const char* filePath, EnModelUpAxis enModelUpAxis,bool shadowDrop=true);

		void Update();

		void Draw(RenderContext& rc);

		//void OnDraw(RenderContext& rc) override;
		void OnRenderModel(RenderContext& rc) override;
		void OnRenderShadowMap(RenderContext& rc, Camera& came);
		void PlayAnimation(int animNo, float interpolateTime = 0.0f)
		{
			m_animation.Play(animNo, interpolateTime);
		}

		/// <summary>
		/// アニメーションの再生中？
		/// </summary>
		bool IsPlayingAnimation() const
		{
			return m_animation.IsPlaying();
		}

		void SetPosition(const Vector3& pos)
		{
			m_position = pos;
		}
		/// <summary>
		/// 座標を設定。
		/// </summary>
		/// <param name="x">x座標</param>
		/// <param name="y">y座標</param>
		/// <param name="z">z座標</param>
		void SetPosition(float x, float y, float z)
		{
			SetPosition({ x, y, z });
		}
		/// <summary>
		/// 回転を設定。
		/// </summary>
		/// <remark>
		/// インスタンシング描画が有効の場合は、この設定は無視されます。
		/// </remark>
		/// <param name="rotation">回転。</param>
		void SetRotation(const Quaternion& rotation)
		{
			m_rotation = rotation;
		}

		const Quaternion GetRotation()
		{
			return m_rotation;
		}

		/// <summary>
		/// 拡大率を設定。
		/// </summary>
		/// <remark>
		/// インスタンシング描画が有効の場合は、この設定は無視されます。
		/// </remark>
		/// <param name="scale">拡大率。</param>
		void SetScale(const Vector3& scale)
		{
			m_scale = scale;
		}
		void SetScale(float x, float y, float z)
		{
			SetScale({ x, y, z });
		}

	/// <summary>
	/// モデルを取得。
	/// </summary>
	/// <returns>モデル</returns>
		Model& GetModel()
		{
			return m_model;
		}

		/// <summary>
		/// スケルトンを取得。
		/// </summary>
		/// <remark>
		/// ボーン名からボーン番号を引いたり、ボーンのワールド行列を参照したいときに使います。
		/// ワールド行列は Update() が計算するので、Update() のあとで参照してください。
		/// </remark>
		/// <returns>スケルトン</returns>
		Skeleton& GetSkeleton()
		{
			return m_skeleton;
		}

		/// <summary>
		/// スケルトンの初期化。
		/// </summary>
		/// <param name="filePath">ファイルパス。</param>
		void InitSkeleton(const char* filePath);
		/// <summary>
		/// アニメーションの初期化。
		/// </summary>
		/// <param name="animationClips">アニメーションクリップ。</param>
		/// <param name="numAnimationClips">アニメーションクリップの数。</param>
		/// <param name="enModelUpAxis">モデルの上向き。</param>
		void InitAnimation(AnimationClip* animationClips,
			int numAnimationClips,
			EnModelUpAxis enModelUpAxis);

		
		float GetAnimationRatio();

		
		//座標拡大回転全てを設定
		void SetTRS(const Vector3& pos, const Quaternion& rotation, const Vector3& scale)
		{
			SetPosition(pos);
			SetRotation(rotation);	
			SetScale(scale);
		}

		/**
		 * @brief モデルのα値を設定する。
		 * @param alpha 設定するα値。
		 */
		inline void SetAlpha(float alpha)
		{
			m_alpha = alpha;
		}

		/*
		 * @brief モデルのα値を取得する。
		 * @return 取得したα値。
		 */
		inline float GetAlpha() const
		{
			return m_alpha;
		}
		// ModelRender クラスの public に追加
/// <summary>
/// ベースの光(方向光・環境光・半球ライト)の倍率を設定する。
/// 1.0=そのまま、0.2=屋内向けに暗くする。ポイントライトは影響を受けない。
/// </summary>
		void SetBaseLightScale(float scale)
		{
			m_baseLightScale = scale;
		}

		/// <summary>
		/// 視線に対するリムライト(カメラから見た輪郭を光らせる)を設定する。
		/// 暗い背景の前に置いた暗いモデル(タイトルの銃など)を浮かせるのに使う。
		/// 光の向きに依らず、アルベドにも掛けずに足すので、黒いモデルでも縁が光る。
		/// 既定は強さ0(無効)で、設定しないモデルの見た目は変わらない。
		/// </summary>
		/// <param name="strength">強さ。0で無効。</param>
		/// <param name="power">絞り。大きいほど縁の細いところだけが光る。</param>
		/// <param name="color">色。</param>
		void SetRimLight(float strength, float power, const Vector3& color)
		{
			m_expandCB.rimStrength = strength;
			m_expandCB.rimPower = power;
			m_expandCB.rimColor[0] = color.x;
			m_expandCB.rimColor[1] = color.y;
			m_expandCB.rimColor[2] = color.z;
		}


		/// <summary>
		/// シーンライトと屋内ボリュームを、このモデル用のコピーに写す(倍率と、αも反映する)。
		/// </summary>
		/// <remark>
		/// 屋内ボリュームはモデルごとではなくシーン全体で1つ持つ。
		/// 設定は RenderingEngine::SetIndoorVolumes(ライティングJSONの indoorVolumes)で行う。
		/// </remark>
		void RefreshLight();

		AnimationClip* m_animationClips = nullptr;		//アニメーションクリップ
		int m_numAnimationClips = 0;					//アニメーションの数
		Vector3 m_position = Vector3::Zero;				//座標
		Quaternion m_rotation = Quaternion::Identity;	//回転
		Vector3 m_scale = Vector3::One;					//拡大率
		EnModelUpAxis m_modelUpAxis = enModelUpAxisZ;	//モデルの上方向
		Animation m_animation;							//アニメーション	
		Model m_model;									//モデル
		Model m_shadowModel;							//影描画用モデル
		bool m_isUpdateAnimation = true;				//アニメーションを更新する？
		Skeleton m_skeleton;							//骨
		float m_animationSpeed = 1.0f;					//アニメーション再生速度
		float m_alpha = 1.0f;							//! モデルのアルファ値。
		EnModelExpandCB m_expandCB;						//! 拡張用の定数バッファ。
		float m_baseLightScale = 1.0f;
	};
}

