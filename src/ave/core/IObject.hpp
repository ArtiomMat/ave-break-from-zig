#pragma once

#include "ave/core/TypeId.hpp"

namespace ave::core
{
class IObject
{
  public:
    virtual ~IObject() = default;

    template <typename T> bool CanDowncast() const
    {
        return m_typeId == TypeId::Of<T>();
    }

    template <typename T> T *Downcast()
    {
        return CanDowncast<T>() ? static_cast<T *>(this) : nullptr;
    }

  private:
    TypeId m_typeId = TypeId::Of<IObject>();
};
} // namespace ave::core
