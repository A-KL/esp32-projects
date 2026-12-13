#pragma once

#include <Arduino.h>
#include "minikame.h"

class CommandExecutor {
  public:
    void init(MiniKame* kame);
    void parseCommand(String command);
  private:
    MiniKame * robot;
    bool running;
};
