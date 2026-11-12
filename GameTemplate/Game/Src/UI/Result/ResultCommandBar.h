#pragma once
#include "stdint.h"

namespace nsApp
{
	namespace nsUI
	{
		/**
		 * @enum  EnResultCommand
		 * @brief リザルトで決まった行き先。
		 */
		enum class EnResultCommand : uint8_t
		{
			None,			//! まだ決まっていない。
			WinningLive,	//! ウイニングライブへ進む。
			Title,			//! タイトルへ戻る。
		};


		/**
		 * @file   ResultCommandBar.h
		 * @brief  リザルト画面の下に並べる2つの大きなボタン。左がウイニングライブ(絵)、右がタイトルへ。
		 * @author Izumida Kiryu
		 * @date   2026/11/10
		 * @details 左右キー(A/D でも可)かマウスで選び、Enter かクリックで決める。
		 *          ウイニングライブは勝ったときだけ選べる。負けたときは暗くして、選べないことを見せる。
		 *          どのシーンへ移るかは決めず、決まった行き先を ResultScene に取りに来てもらう。
		 * @note   ResultBoard との違い:
		 *         ResultBoard は集計を見せるだけで入力を持たない。こちらは入力を受けて行き先を決める。
		 */
		class ResultCommandBar
		{
		public:
			/* コンストラクタとデストラクタ。*/
			ResultCommandBar() = default;
			virtual ~ResultCommandBar() = default;


		public:
			/**
			 * @brief ボタンを用意する。
			 * @param bCanWinningLive ウイニングライブを選べるなら true(勝ったとき)。
			 */
			void Init(bool bCanWinningLive);

			/**
			 * @brief 入力を受けて選択を動かし、決まったら行き先を控える。
			 * @param fDeltaTime 前のフレームからの経過時間(秒)。
			 */
			void Update(float fDeltaTime);

			/**
			 * @brief 描画する。
			 * @param rc レンダリングコンテキスト。
			 */
			void Draw(RenderContext& rc);

			/**
			 * @brief 決まった行き先を取り出す。取り出すと未決定に戻る。
			 * @return 決まった行き先。決まっていなければ EnResultCommand::None。
			 */
			EnResultCommand PopDecidedCommand();


		private:
			/**
			 * @struct CommandButton
			 * @brief  ボタン1つぶんの見た目。白い縁・色の付いた板・大小2段の文字からなる。
			 *         絵のボタンは、縁も文字も描かれた1枚の絵(stBodySprite_)だけを使う。
			 */
			struct CommandButton
			{
				SpriteRender stRimSprite_;		//! 一回り大きく敷く白い縁。
				SpriteRender stBodySprite_;		//! 色の付いた板。絵のボタンでは絵そのもの。
				FontRender stMainFont_;			//! 大きな文字(行き先)。
				FontRender stSubFont_;			//! 小さな文字(英語の添え書き)。
				Vector3 vCenter_;				//! 板の中心。
				Vector2 vSize_;					//! 板の幅と高さ(拡大前)。マウスの当たり判定に使う。
				Vector4 vBodyColor_;			//! 板の色。
				bool bIsEnabled_ = true;		//! 選べるか。
				bool bIsImage_ = false;			//! 絵のボタンか。
			};

			/**
			 * @brief ボタンを1つ用意する。
			 * @param stButton 用意するボタン。
			 * @param vCenter 板の中心。
			 * @param vBodyColor 板の色。
			 * @param pMainText 大きな文字。
			 * @param pSubText 小さな文字。
			 * @param bIsEnabled 選べるなら true。
			 */
			void SetupButton(CommandButton& stButton, const Vector3& vCenter, const Vector4& vBodyColor, const wchar_t* pMainText, const wchar_t* pSubText, bool bIsEnabled);

			/**
			 * @brief 縁も文字も描かれた1枚の絵で、ボタンを1つ用意する。
			 * @param stButton 用意するボタン。
			 * @param vCenter 絵の中心。
			 * @param pImagePath 絵(DDS)のパス。
			 * @param fWidth 絵の幅。
			 * @param fHeight 絵の高さ。
			 * @param bIsEnabled 選べるなら true。
			 */
			void SetupImageButton(CommandButton& stButton, const Vector3& vCenter, const char* pImagePath, float fWidth, float fHeight, bool bIsEnabled);

			/**
			 * @brief 選ばれているかに合わせて、ボタンの大きさと明るさを決め直す。
			 * @param stButton 決め直すボタン。
			 * @param bIsSelected 選ばれていれば true。
			 */
			void RefreshButton(CommandButton& stButton, bool bIsSelected);

			/**
			 * @brief マウスがボタンの上にあれば、そのボタンの番号を返す。
			 * @return ボタンの番号。どれにも乗っていなければ -1。
			 */
			int FindHoveredButton() const;

			/**
			 * @brief 選べるボタンなら選択を移す。
			 * @param iIndex 移す先のボタンの番号。
			 */
			void Select(int iIndex);


		private:
			static constexpr int iButtonNum_ = 2;	//! ボタンの数(左:ウイニングライブ / 右:タイトル)。

			CommandButton stButtons_[iButtonNum_];	//! ボタン。左から順。
			FontRender stGuideFont_;				//! 操作ガイド。
			int iSelectedIndex_ = 0;				//! 選ばれているボタンの番号。
			float fPulseTime_ = 0.0f;				//! 選ばれたボタンを脈打たせるための時間(秒)。
			bool bWasPressLeft_ = false;			//! 前フレームに左キーが押されていたか。
			bool bWasPressRight_ = false;			//! 前フレームに右キーが押されていたか。
			Vector2 vPrevMousePos_ = Vector2::Zero;	//! 前フレームのマウスの位置。動かしたときだけ乗ったボタンを選ぶのに使う。
			EnResultCommand enDecidedCommand_ = EnResultCommand::None;	//! 決まった行き先。
		};
	}
}
