#pragma once

#include <memory>
#include <mutex>

template<typename T>
class Singleton
{
public:
	~Singleton() {

	}

	static std::shared_ptr<T>& GetInst() {
		static std::once_flag s_flag;
		std::call_once(s_flag, [&]() {
			_inst = std::shared_ptr<T>(new T);
		});

		return _inst;
	}

protected:
	Singleton() = default;
	Singleton(const Singleton&) = delete;
	Singleton& operator = (const Singleton&) = delete;

	static std::shared_ptr<T> _inst;
};

template<typename T>
std::shared_ptr<T> Singleton<T>::_inst = nullptr;