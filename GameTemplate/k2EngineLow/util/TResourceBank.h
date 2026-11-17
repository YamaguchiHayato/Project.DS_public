#pragma once

#include <memory>
#include <mutex>

namespace nsK2EngineLow {
	/**
	 * @class TResourceBank
	 * @brief ファイルパスをキーにリソースを保持し、同じファイルの二重読み込みを防ぐ。
	 * @note  ロード中はワーカースレッド(T1/T2)とメインスレッド(T0)の両方から呼ばれるため、
	 *        Get と Regist は排他制御している。
	 * @date 2026/11/11: 最終更新日。
	 */
	template<class TResource>
	class TResourceBank : public Noncopyable {
	public:
		/**
		 * @brief リソースを取得する。
		 * @param filePath ファイルパス。
		 * @return リソース。nullptr ならバンクに登録されていない。
		 */
		TResource* Get(const char* filePath)
		{
			/* 他スレッドの登録と同時に検索しないようロックする。*/
			std::lock_guard<std::mutex> lock(m_mutex);
			auto it = m_resourceMap.find(filePath);
			/* 登録済みならリソースを返す。*/
			if (it != m_resourceMap.end())
				return it->second.get();

			return nullptr;
		}


		/**
		 * @brief リソースを登録する。
		 * @param filePath ファイルパス。
		 * @param resource 登録するリソース。登録後はバンクが破棄する。
		 * @note  登録済みのパスなら何もしない。その場合 resource はバンクに入らないため、呼び出し側で破棄すること。
		 */
		void Regist(const char* filePath, TResource* resource)
		{
			/* 他スレッドの検索・登録と同時に書き換えないようロックする。*/
			std::lock_guard<std::mutex> lock(m_mutex);
			auto it = m_resourceMap.find(filePath);
			if (it == m_resourceMap.end()) {
				/* 未登録。*/
				m_resourceMap.insert(std::pair< std::string, TResourcePtr>(filePath, resource));
			}
		}


	private:
		using TResourcePtr = std::unique_ptr<TResource>; //! リソースの所有権を持つスマートポインタ。
		std::map<std::string, TResourcePtr> m_resourceMap; //! ファイルパスとリソースの対応表。
		std::mutex m_mutex; //! m_resourceMap の排他制御。T1/T2 の読み込みジョブからも呼ばれるため。
	};
}