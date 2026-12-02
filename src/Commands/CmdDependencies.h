#pragma once
#include "ICommand.h"
#include "FastPadUI.h"

class CCmdDependencies : public ICommand
{
public:
    using ICommand::ICommand;
    UINT    GetCmdId() override { return cmdDependencies; }
    bool    Execute() override;
    HRESULT IUICommandHandlerUpdateProperty(REFPROPERTYKEY key, const PROPVARIANT*, PROPVARIANT* value) override;
    void    OnLangChanged() override;
    void    TabNotify(TBHDR* notification) override;
};
