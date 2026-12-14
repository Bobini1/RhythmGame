#pragma once

#include <QVariant>
#include <cstddef>

namespace support {

// A typed null is distinct from an invalid QVariant in QML and stored keys.
inline auto
nullVariant() -> QVariant
{
    return QVariant::fromMetaType(QMetaType::fromType<std::nullptr_t>());
}

} // namespace support
