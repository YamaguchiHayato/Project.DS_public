#pragma once
#include <string>
#include <vector>
#include <DirectXMath.h>

namespace nsK2EngineLow {

    struct PMXModel;
    class VPDLoader;

    /// <summary>
    /// PMX モデルの1つの姿勢（ボーンごとのローカルの回転・移動）と、そこから求めたモデル空間の姿勢。
    /// </summary>
    /// <remarks>
    /// VPD を当てる・混ぜる、ボーンのグローバルな位置と向きを読む、
    /// 「このボーンをモデル空間でこの向きにする」とローカル回転を逆算する（IK を外で解くため）、ができる。
    /// PMXRender::SetPose に渡すと、この姿勢で描かれる（VMD の代わり）。
    ///
    /// 姿勢の計算は PMXRender と同じ（親→子の順にローカル → グローバル、回転・移動の付与あり）。
    /// ゲーム側がここで読んだボーンの位置と、画面に描かれるボーンの位置が一致する。
    /// 足ＩＫなどの IK ボーンは解かない（PMXRender 側は従来どおり解く）。
    ///
    /// クォータニオンの掛け算は XMQuaternionMultiply(A, B) =「A のあとに B」。
    /// グローバル回転は「ローカル回転のあとに親のグローバル回転」。
    /// </remarks>
    class PMXPose
    {
    public:
        /// モデルに合わせて作り直し、基準姿勢にする
        void Init(const PMXModel& model);

        bool IsInited() const { return m_model != nullptr; }
        const PMXModel* GetModel() const { return m_model; }

        /// 全ボーンを基準姿勢（回転なし・移動なし）へ戻す
        void Reset();

        /// <summary>
        /// 今の姿勢を VPD の姿勢へ rate だけ寄せる（回転は球面線形、移動は線形）。
        /// VPD に書かれていないボーンは基準姿勢へ寄せる。
        /// rate=1 なら VPD そのものになる。2つの VPD を混ぜるときは、1つめを 1、2つめを混ぜる割合で呼ぶ。
        /// </summary>
        void Blend(const VPDLoader& vpd, float rate);

        /// ローカルの回転・移動から、モデル空間の姿勢を求め直す
        void Update();

        /// 名前（UTF-8）からボーン番号を引く。無ければ -1
        int FindBone(const std::string& utf8Name) const;
        int GetBoneCount() const { return (int)m_localRotation.size(); }

        /// モデル空間でのボーンの位置（Update 後の値）
        const DirectX::XMFLOAT3& GetGlobalPosition(int bone) const { return m_globalPosition[bone]; }
        /// モデル空間でのボーンの向き（Update 後の値）
        const DirectX::XMFLOAT4& GetGlobalRotation(int bone) const { return m_globalRotation[bone]; }
        /// 基準姿勢でのボーンの位置
        DirectX::XMFLOAT3 GetRestPosition(int bone) const;

        /// ローカル回転（付与を掛ける前の、ボーン自身の回転）
        const DirectX::XMFLOAT4& GetLocalRotation(int bone) const { return m_localRotation[bone]; }
        void SetLocalRotation(int bone, const DirectX::XMFLOAT4& rotation) { m_localRotation[bone] = rotation; }
        const DirectX::XMFLOAT3& GetLocalTranslation(int bone) const { return m_localTranslation[bone]; }
        void SetLocalTranslation(int bone, const DirectX::XMFLOAT3& translation) { m_localTranslation[bone] = translation; }

        /// <summary>
        /// モデル空間でのボーンの向きが rotation になるよう、ローカル回転を決めて姿勢を求め直す。
        /// 親の向きは今の値を使う（親から順に呼ぶこと）。
        /// </summary>
        void SetGlobalRotation(int bone, const DirectX::XMFLOAT4& rotation);

        /// PMXRender が使う（ボーンの currentRotation / currentPosition へ写す元）
        const std::vector<DirectX::XMFLOAT4>& GetLocalRotations() const { return m_localRotation; }
        const std::vector<DirectX::XMFLOAT3>& GetLocalTranslations() const { return m_localTranslation; }

    private:
        const PMXModel* m_model = nullptr;
        std::vector<DirectX::XMFLOAT4> m_localRotation;    // ボーン自身の回転（VPD/VMD のキーに当たる値）
        std::vector<DirectX::XMFLOAT3> m_localTranslation; // ボーン自身の移動
        std::vector<DirectX::XMFLOAT4> m_effectiveRotation; // 付与を掛けたあとの回転（作業用）
        std::vector<DirectX::XMFLOAT3> m_effectiveTranslation;
        std::vector<DirectX::XMFLOAT4> m_globalRotation;   // モデル空間の向き
        std::vector<DirectX::XMFLOAT3> m_globalPosition;   // モデル空間の位置
    };
}
