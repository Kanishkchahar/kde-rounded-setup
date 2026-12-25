#pragma once
#include <QObject>
#include <functional>
#include <vector>
namespace Ui { class Form; }
namespace ShapeCorners {
class EasyControls final : public QObject {
public:
    EasyControls(Ui::Form &ui, QObject *parent);
    void refresh();
private:
    std::vector<std::function<void()>> readers;
};
}
