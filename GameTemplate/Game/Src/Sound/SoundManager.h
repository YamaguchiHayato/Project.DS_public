/**
 * SoundManager.h
 * サウンド管理
 * 必要なサウンドファイルを読み込んだり再生したりなど管理する
 */
#pragma once
#include "src/sound/Types.h"
#include <array>

namespace nsApp {

    /** サウンド用のハンドル名 */
    using SoundHandle = uint32_t;
    /** ハンドル無効値 */
    static constexpr SoundHandle INVALID_SOUND_HANDLE = 0xffffffff;


    /**
     * サウンド管理クラス
     */
    class SoundManager
    {
    private:
        static constexpr size_t MAX_SE_VOICES = 12;          //同時に保持・再利用するSEボイス枠数
        static constexpr int INVALID_SOUND_KIND = -1;        //未割当スロットの音源種別
        static constexpr size_t INITIAL_STEAL_INDEX = 0;     //上書き巡回の初期位置
        static constexpr SoundHandle FIRST_SOUND_HANDLE = 0; //払い出しハンドルの初期値

        /** SEボイス再利用スロット1枠分の管理情報 */
        struct SeSlot
        {
            SoundHandle handle_ = INVALID_SOUND_HANDLE; //割り当てたユニークハンドル
            SoundSource* source_ = nullptr;             //SE音源本体（GameObjectManager所有）
            int kind_ = INVALID_SOUND_KIND;             //最後にInitした音源種別
            bool is3D_ = false;                         //最後にInitした3Dサウンドフラグ
        };

        /** BGM用のサウンドソースインスタンスを保持 */
        SoundSource* bgm_ = nullptr;
        /** SE再利用スロット（固定12枠） */
        std::array<SeSlot, MAX_SE_VOICES> seSlots_{};
        /** 全枠再生中時に奪う枠の巡回位置 */
        size_t nextStealIndex_ = INITIAL_STEAL_INDEX;
        /** ハンドル払い出し連番 */
        SoundHandle soundHandleCount_ = FIRST_SOUND_HANDLE;


    private:
        SoundManager();
        ~SoundManager();

        /** 同じ種別・3D設定で再生終了済みの再利用スロットを探す */
        SeSlot* FindSameKindIdleSlot(int kind, bool is3D);

        /** 新規または再初期化して使うSEスロットを確保する */
        SeSlot* AcquireSeSlot();

        /** 指定スロットへハンドルを払い出し、必要に応じて再初期化して再生する */
        SoundHandle PlayOnSlot(SeSlot& slot, int kind, bool isLoop, bool is3D, bool needsInit);


    public:
        /**
         * 更新処理
         * NOTE: 不要になったインスタンスの削除など
         */
        void Update();


    public:
        /** BGM再生 */
        void PlayBGM(const int kind);
        /** BGM停止 */
        void StopBGM();

        /** SE再生 */
        SoundHandle PlaySE(const int kind, const bool isLoop = false, const bool is3D = false);
        /** SE停止 */
        void StopSE(const SoundHandle handle);


        SoundSource* FindSE(const SoundHandle handle)
        {
            //無効ハンドルは検索しない
            if (handle == INVALID_SOUND_HANDLE) {
                return nullptr;
            }
            //一致するハンドルを持つスロットを返す
            for (const SeSlot& slot : seSlots_) {
                if (slot.handle_ == handle && slot.source_ != nullptr) {
                    return slot.source_;
                }
            }
            return nullptr;
        }



    private:
        /** 自身のインスタンス */
        static SoundManager* instance_;


    public:
        /**
         * インスタンスを作る
         */
        static void CreateInstance()
        {
            if (!instance_) instance_ = new SoundManager();
        }


        /**
         * インスタンスを取得
         */
        static SoundManager& Get()
        {
            return *instance_;
        }


        /**
         * インスタンスを破棄
         */
        static void DestroyInstance();
    };


    /******************************************************************************/


    /** サウンドマネージャーを管理するためのオブジェクト */
    class SoundManagerObject :public IGameObject
    {
    public:
        SoundManagerObject();
        ~SoundManagerObject();


    public:
        bool Start()override;
        void Update()override;
    };
}