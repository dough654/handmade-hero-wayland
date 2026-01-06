#include <stdio.h>

void foo(const char* thing) {
  printf("Fooing %s", thing);
}

int main() {
  printf("Hello, Handmade\n");
  const char *x = "abcd";
  foo(x);
  return 0;
}

