#pragma once

#include <QStringView>

namespace gameplay_logic::lr2_skin {
inline bool
isBeatorajaHeaderCommand(QStringView command)
{
    return command == u"#CUSTOMOFFSET" ||
           command == u"#CUSTOMOPTION_ADDITION_SETTING";
}
}
