#pragma once
#include <string>
#include <vector>
#include <DirectXMath.h>

namespace nsK2EngineLow {

    /// VPD の1ボーンぶんの姿勢（基準姿勢からの差分）
    struct VPDBonePose
    {
        std::string name;                       // ボーン名（UTF-8。PMXModel::boneIndexByName と同じ表記）
        DirectX::XMFLOAT3 position = { 0, 0, 0 }; // 親からの移動量（基準姿勢からの差分）
        DirectX::XMFLOAT4 rotation = { 0, 0, 0, 1 }; // 回転（クォータニオン x,y,z,w。VMD と同じく PMX の座標のまま）
    };

    /// VPD の1モーフぶんの重み
    struct VPDMorphWeight
    {
        std::string name;   // モーフ名（UTF-8）
        float weight = 0.0f;
    };

    /// <summary>
    /// MMD のポーズファイル（.vpd）の読み込み。
    /// </summary>
    /// <remarks>
    /// VPD は1つの姿勢を書いた Shift-JIS のテキスト。MMD の「ポーズデータ読込/保存」の形式。
    ///   Bone0{右腕
    ///     0.000000,0.000000,0.000000;          // trans x,y,z
    ///     0.000000,0.000000,0.130526,0.991445; // Quaternion x,y,z,w
    ///   }
    /// 回転は VMD と同じく PMX の座標系のまま使える。名前は UTF-8 へ直して持つ。
    /// パスは UTF-8 で受け取る（日本語のファイル名でも開けるよう、ワイド文字に直して開く）。
    /// </remarks>
    class VPDLoader
    {
    public:
        /// 読み込む。失敗したら false（中身は空になる）
        bool Load(const std::string& utf8Path);

        bool IsLoaded() const { return m_isLoaded; }
        const std::vector<VPDBonePose>& GetBones() const { return m_bones; }
        const std::vector<VPDMorphWeight>& GetMorphs() const { return m_morphs; }

        /// 名前でボーンの姿勢を探す（無ければ nullptr）
        const VPDBonePose* FindBone(const std::string& utf8Name) const;

    private:
        bool Parse(const std::string& utf8Text);

    private:
        std::vector<VPDBonePose> m_bones;
        std::vector<VPDMorphWeight> m_morphs;
        bool m_isLoaded = false;
    };
}
