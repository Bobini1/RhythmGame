#pragma once

#include <QStringView>

namespace themes::lr2 {
inline bool
isBeatorajaHeaderCommand(QStringView command)
{
    return command == u"#CUSTOMOFFSET" ||
           command == u"#CUSTOMOPTION_ADDITION_SETTING";
}
}
