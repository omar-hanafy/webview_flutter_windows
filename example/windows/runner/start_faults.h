#ifndef RUNNER_START_FAULTS_H_
#define RUNNER_START_FAULTS_H_

#include <flutter/method_call.h>
#include <flutter/method_result.h>

// Takes away what a webview needs to start and gives it back, for the tests in
// integration_test. The plugin has no code for this. Returns false if |call| is
// about something else.
bool HandleStartFault(const flutter::MethodCall<>& call,
                      flutter::MethodResult<>& result);

#endif  // RUNNER_START_FAULTS_H_
