#include "glGrib/Options.h"
#include <iostream>
#include <chrono>
#include <map>
using namespace glGrib;
int main ()
{
  Options opts;
  OptionsParser p; opts.traverse ("", &p);
  std::vector<std::string> names; p.getOptions (&names);
  std::map<std::string,int> types; int hidden = 0, blocks = 0;
  for (auto & n : names) { auto o = const_cast<OptionsParserDetail::optionBase*> (p.getOption (n)); types[o->type ()]++; if (o->hidden) hidden++; }
  std::cout << "options " << names.size () << " hidden " << hidden << std::endl;
  for (auto & t : types) std::cout << "  " << t.first << " " << t.second << std::endl;
  auto t0 = std::chrono::steady_clock::now ();
  int N = 200;
  for (int i = 0; i < N; i++) { OptionsParser q; opts.traverse ("", &q); }
  auto t1 = std::chrono::steady_clock::now ();
  for (int i = 0; i < N; i++) { Options o2 = opts; (void)o2; }
  auto t2 = std::chrono::steady_clock::now ();
  OptionsView v1, v2;
  for (int i = 0; i < N; i++) { bool b = (v1 == v2); (void)b; }
  auto t3 = std::chrono::steady_clock::now ();
  OptionsField f1, f2;
  for (int i = 0; i < N; i++) { bool b = (f1 == f2); (void)b; }
  auto t4 = std::chrono::steady_clock::now ();
  auto ms = [N](std::chrono::steady_clock::duration d) { return std::chrono::duration<double,std::milli>(d).count () / N; };
  std::cout << "traverse Options into parser " << ms (t1-t0) << " ms" << std::endl;
  std::cout << "copy Options " << ms (t2-t1) << " ms, sizeof " << sizeof (Options) << std::endl;
  std::cout << "OptionsView == " << ms (t3-t2) << " ms" << std::endl;
  std::cout << "OptionsField == " << ms (t4-t3) << " ms" << std::endl;
}
