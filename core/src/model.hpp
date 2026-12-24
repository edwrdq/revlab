// The engine being edited: an engine file in memory, the commands that change it, share codes and files.
#pragma once
#include <functional>
#include <string>
#include <vector>
#include "json.hpp"
#include "spec.hpp"

namespace rl {
struct Param {                       // one number the user can set
  enum Kind { Piston = 1, Rotary = 2, Both = 3 };
  const char *cmd, *label, *part; int kind; double lo, hi, step, def; const char* unit; bool more;
  std::function<double(const EngineSpec&)> get;
  std::function<void(Json& file, const EngineSpec& now, double v)> put;
};
const std::vector<Param>& params();

class Model {
 public:
  using Loader = std::function<Json(const std::string& id)>;  // reads an example engine's file; throws if there is none
  struct Line { std::string text; bool bad = false; };
  Model();                                                    // the first engine: 2.0 L inline-4 with the default values
  static Model example(const std::string& id, const Loader& load);
  static Model from_code(const std::string& code, const Loader& load);  // throws, saying what is wrong
  static Model from_file(const std::string& text, const Loader& load);

  // `words`: a command in upper case and its values. False if it isn't one that changes the model. Lines for the log go to `out`,
  // the command that was really carried out first; none if nothing changed.
  bool run(const std::vector<std::string>& words, std::vector<Line>& out);
  const EngineSpec& spec() const { return spec_; }
  std::string code() const;
  std::string to_file() const;
  Json form() const;                                          // what the page shows on the left
  const std::string& base_id() const { return base_id_; }
  static std::string help();
  static std::string short_number(double v);

 private:
  Json file_, base_;
  std::string base_id_;
  EngineSpec spec_;
  static Json plain(const EngineSpec& s, const Json& from);   // the simple description alone: what is measured of an example goes
  void set_param(const Param& p, const std::string& text, std::vector<Line>& out);
  bool accept(Json next, std::vector<Line>& out);             // builds the engine; keeps the old one and says why if that fails
  bool own_cams() const { return file_.find("cams") != nullptr; }
  bool own_ports() const { return file_.find("intake_ports") != nullptr; }
  bool base_cams() const { return own_cams() && !file_.find("cam_percent") && base_.find("cams"); }  // still those of the example, or changed from them
  std::string port_set() const { const Json* p = file_.find("port"); return p ? file_.get("port", "side") : own_ports() && !base_id_.empty() ? "own" : "side"; }  // where the ports come from
  bool exact_ = false;                                        // reading a code: values need not fall on a step
};
}  // namespace rl
