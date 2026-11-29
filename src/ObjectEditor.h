#pragma once
#include <functional>
#include <string>

// Modeless, selection-bound native tool window; it owns no graphics resources.
class ObjectEditor {
public:
  bool Create(void *owner, std::function<void(double)> applySpin);
  void SetObject(const std::string &name, bool editable, double spin,
                 double referenceRadiusAu,double chargeFraction=0);
  void SetDisk(bool enabled,double thickness,double temperature,std::function<void(double,double)> callback);
  void Toggle();
  void Hide();
  bool Visible() const { return visible; }
  bool Editable() const { return editable; }
  void *NativeHandle() const { return window; }
  void Release();
  enum Control {
    SpinValue = 4101,
    SpinSlider = 4102,
    Apply = 4103,
    Reset = 4104,
    Decrease = 4105,
    Increase = 4106,
    Close = 4107,
    ObjectName = 4108,
    Details = 4109,
    Status = 4110,
    Thickness = 4112, Temperature = 4113, ApplyDisk = 4114
  };

private:
  friend struct ObjectEditorWin32;
  void BuildControls();
  void Layout();
  void SyncControls();
  void ApplyValue(double value);
  void ApplyText();
  void ApplyDiskText();
  void SetStatus(const wchar_t *text);
  void *window = nullptr;
  void *owner = nullptr;
  void *font = nullptr;
  void *brush = nullptr;
  bool visible = false, editable = false, syncing = false;
  double spin = .8, referenceRadiusAu = 1, chargeFraction = 0;
  std::string objectName;
  std::function<void(double)> applySpin;
  std::function<void(double,double)> applyDisk;
  bool diskEditable=false;
  double diskThickness=1,diskTemperature=12000;
};
