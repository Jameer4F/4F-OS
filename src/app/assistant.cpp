#include "assistant.h"
#include <ctype.h>

namespace {
String lowerCopy(String s) {
  s.toLowerCase();
  s.trim();
  return s;
}
}

String Assistant::replyTo(const String &input) {
  const String q = lowerCopy(input);
  if (q.length() == 0) return "I didn't catch that. Try a command.";
  if (q.indexOf("hello") >= 0 || q == "hi" || q.indexOf("hey") >= 0)
    return "Hello. I'm 4F, your local assistant.";
  if (q.indexOf("your name") >= 0 || q.indexOf("who are you") >= 0)
    return "I'm 4F. I run locally on this T-Embed.";
  if (q.indexOf("time") >= 0)
    return "The clock is not configured yet. Set the time in a future update.";
  if (q.indexOf("help") >= 0)
    return "Try: hello, who are you, status, or help.";
  if (q.indexOf("status") >= 0)
    return "Core systems are running. Offline command mode is active.";
  if (q.indexOf("thank") >= 0)
    return "You're welcome.";
  return "I can handle a few built-in commands offline. More local skills can be added.";
}
