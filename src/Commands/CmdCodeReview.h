#pragma once
#include "ICommand.h"
#include "RevPadUI.h"

class CCmdCodeReview : public ICommand
{
public:
    using ICommand::ICommand;
    UINT GetCmdId() override { return cmdCodeReview; }
    bool Execute() override;
};
