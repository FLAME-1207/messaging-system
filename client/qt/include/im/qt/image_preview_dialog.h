#pragma once

#include <QByteArray>
#include <QDialog>
#include <QString>

class QLabel;
class QPushButton;

namespace im::qt {

class ImagePreviewDialog final : public QDialog {
    Q_OBJECT

public:
    ImagePreviewDialog(QByteArray content,
                       QString suggestedName,
                       QWidget* parent = nullptr);

private:
    void saveOriginal();

    QByteArray _content;
    QString _suggested_name;
    QLabel* _image_label;
    QLabel* _status_label;
    QPushButton* _save_button;
};

} // namespace im::qt
