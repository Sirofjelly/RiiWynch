#pragma once

void setupWebUI();
// Called by loop(): runs at most one waiting web request and never waits for the phone
void handleWebUI(bool engineRunning);
