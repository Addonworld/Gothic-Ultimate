#pragma once

#include <Tempest/Widget>
#include <Tempest/Event>

#include <string>
#include <string_view>
#include <vector>

// Gothic Saga: advanced graphics settings, F1. Values are kept in Gothic.ini and applied at once,
// except of options, that need pipelines of other kind - those are marked and wait for restart
class GfxMenu : public Tempest::Widget {
  public:
    GfxMenu();

    bool isActive() const { return active; }
    void open();
    void close();
    void setFps(double v) { fps = v; }

    void keyDownEvent(Tempest::KeyEvent& e) override;

    static constexpr std::string_view Section = "SAGA_GRAFIKA";

  protected:
    void paintEvent(Tempest::PaintEvent& e) override;

  private:
    struct Value {
      int         v = 0;
      std::string text;
      };
    struct Row {
      std::string        name, hint;
      std::string_view   section, key;
      std::vector<Value> values;
      int                started = -1; // value of start, for options that wait for restart
      };

    void   add(std::string_view name, std::string_view sec, std::string_view key, bool restart,
               const std::vector<std::pair<int,std::string_view>>& val, std::string_view hint);
    size_t current(const Row& r) const;
    void   change(int dir);

    std::vector<Row> rows;
    size_t           cursor = 0;
    bool             active = false;
    double           fps    = 0;
  };
