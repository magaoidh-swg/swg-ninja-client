#ifndef SWG_UI_SCRIPT_ENGINE_H
#define SWG_UI_SCRIPT_ENGINE_H
#include "UIString.h"
class UIBaseObject;
// UIScriptEngine::Execute, Tokenize, BuildExpressionTree, Evaluate
namespace UIScriptEngine { bool Execute(const UIString &script, UIBaseObject *context); }
#endif
