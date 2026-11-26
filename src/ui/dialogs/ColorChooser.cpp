#include "ui/dialogs/ColorChooser.h"

#include "ui/widgets/ColorWheel.h"

#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>

namespace fr::ui {

namespace {
// Designer geometry (client coordinates) of the invisible panels the wheel is drawn into.
const QRect PnlColor(8, 8, 224, 216);
const QRect PnlBrightness(240, 8, 24, 216);
const QRect PnlAlpha(287, 8, 24, 216);
const QRect PnlSelectedColor(328, 70, 64, 24);
}  // namespace

ColorChooser::ColorChooser(QWidget* parent) : QDialog(parent) {
    setWindowTitle(tr("Select color"));
    setWindowFlags(windowFlags() & ~Qt::WindowContextHelpButtonHint);
    setFixedSize(400, 428);  // FormBorderStyle.FixedDialog, ClientSize 400 x 428

    auto* btnOK = new QPushButton(tr("OK"), this);
    btnOK->setGeometry(328, 8, 64, 26);
    btnOK->setDefault(true);
    connect(btnOK, &QPushButton::clicked, this, &QDialog::accept);
    auto* btnCancel = new QPushButton(tr("Cancel"), this);
    btnCancel->setGeometry(328, 40, 64, 24);
    connect(btnCancel, &QPushButton::clicked, this, &QDialog::reject);

    auto makeCaption = [this](const QString& text, int y) {
        auto* l = new QLabel(text, this);
        l->setGeometry(8, y, 72, 18);
        l->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        return l;
    };
    auto makeScrollBar = [this](int y) {
        auto* s = new QScrollBar(Qt::Horizontal, this);
        s->setGeometry(80, y, 256, 18);
        s->setRange(0, 255);
        s->setPageStep(1);
        s->setSingleStep(1);
        return s;
    };
    auto makeValueLabel = [this](int y) {
        auto* l = new QLabel(this);
        l->setGeometry(344, y - 2, 40, 23);
        l->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
        return l;
    };

    // Tab order follows the designer TabIndex values (scroll bars: hue, saturation, brightness, red, green, blue, alpha).
    makeCaption(tr("Hue"), 232);
    makeCaption(tr("Saturation"), 256);
    makeCaption(tr("Brightness"), 280);
    makeCaption(tr("Red"), 312);
    makeCaption(tr("Green"), 336);
    makeCaption(tr("Blue"), 360);
    makeCaption(tr("Alpha"), 384);
    hsbHue_ = makeScrollBar(232);
    hsbSaturation_ = makeScrollBar(256);
    hsbBrightness_ = makeScrollBar(280);
    hsbRed_ = makeScrollBar(312);
    hsbGreen_ = makeScrollBar(336);
    hsbBlue_ = makeScrollBar(360);
    hsbAlpha_ = makeScrollBar(384);
    lblHue_ = makeValueLabel(232);
    lblSaturation_ = makeValueLabel(256);
    lblBrightness_ = makeValueLabel(280);
    lblRed_ = makeValueLabel(312);
    lblGreen_ = makeValueLabel(336);
    lblBlue_ = makeValueLabel(360);
    lblAlpha_ = makeValueLabel(384);

    for (QScrollBar* s : {hsbHue_, hsbSaturation_, hsbBrightness_})
        connect(s, &QScrollBar::valueChanged, this, [this] { handleHSVScroll(); });
    for (QScrollBar* s : {hsbRed_, hsbGreen_, hsbBlue_, hsbAlpha_})
        connect(s, &QScrollBar::valueChanged, this, [this] { handleARGBScroll(); });
    setTabOrder(btnOK, btnCancel);

    // ColorChooser2_Load
    myColorWheel_ = std::make_unique<ColorWheel>(PnlColor, PnlBrightness, PnlAlpha, PnlSelectedColor);
    myColorWheel_->colorChanged = [this](const ColorHandler::ARGB& argb, const ColorHandler::AHSV& ahsv) {
        setARGB(argb);
        setAHSV(ahsv);
    };
    setARGB(argb_);
    setAHSV(ahsv_);
}

ColorChooser::~ColorChooser() = default;

QColor ColorChooser::color() const { return myColorWheel_->color(); }

void ColorChooser::setColor(const QColor& value) {
    changeType_ = ChangeStyle::ARGB;
    argb_ = ColorHandler::ARGB(value.alpha(), value.red(), value.green(), value.blue());
    ahsv_ = ColorHandler::ARGBtoAHSV(argb_);
    // FastRoute: the original applied the values in its Load handler; here they are applied immediately so the
    // dialog is consistent before it is shown (and color() returns the new color without a paint).
    myColorWheel_->calcCoordsAndUpdate(ahsv_);
    setARGB(argb_);
    setAHSV(ahsv_);
    update();
}

void ColorChooser::paintEvent(QPaintEvent*) {
    QPainter g(this);
    switch (changeType_) {
    case ChangeStyle::AHSV: myColorWheel_->draw(g, ahsv_); break;
    case ChangeStyle::MouseMove:
    case ChangeStyle::None: myColorWheel_->draw(g, selectedPoint_); break;
    case ChangeStyle::ARGB: myColorWheel_->draw(g, argb_); break;
    }
}

void ColorChooser::mousePressEvent(QMouseEvent* e) { handleMouse(e); }
void ColorChooser::mouseMoveEvent(QMouseEvent* e) { handleMouse(e); }

void ColorChooser::mouseReleaseEvent(QMouseEvent*) {
    myColorWheel_->setMouseUp();
    changeType_ = ChangeStyle::None;
}

void ColorChooser::handleMouse(QMouseEvent* e) {
    if (e->buttons() & Qt::LeftButton) {
        changeType_ = ChangeStyle::MouseMove;
        selectedPoint_ = e->position().toPoint();
        update();
    }
}

void ColorChooser::setARGBLabels(const ColorHandler::ARGB& argb) {
    refreshText(lblAlpha_, argb.alpha);
    refreshText(lblRed_, argb.red);
    refreshText(lblBlue_, argb.blue);
    refreshText(lblGreen_, argb.green);
}

void ColorChooser::setAHSVLabels(const ColorHandler::AHSV& ahsv) {
    refreshText(lblHue_, ahsv.hue);
    refreshText(lblSaturation_, ahsv.saturation);
    refreshText(lblBrightness_, ahsv.value);
}

void ColorChooser::setARGB(const ColorHandler::ARGB& argb) {
    refreshValue(hsbAlpha_, argb.alpha);
    refreshValue(hsbRed_, argb.red);
    refreshValue(hsbBlue_, argb.blue);
    refreshValue(hsbGreen_, argb.green);
    setARGBLabels(argb);
}

void ColorChooser::setAHSV(const ColorHandler::AHSV& ahsv) {
    refreshValue(hsbHue_, ahsv.hue);
    refreshValue(hsbSaturation_, ahsv.saturation);
    refreshValue(hsbBrightness_, ahsv.value);
    setAHSVLabels(ahsv);
}

void ColorChooser::refreshValue(QScrollBar* hsb, int value) {
    // WinForms ScrollBar.Scroll is raised only by user interaction; block valueChanged for programmatic updates.
    const QSignalBlocker blocker(hsb);
    hsb->setValue(value);
}

void ColorChooser::refreshText(QLabel* lbl, int value) { lbl->setText(QString::number(value)); }

void ColorChooser::handleHSVScroll() {
    changeType_ = ChangeStyle::AHSV;
    ahsv_ = ColorHandler::AHSV(hsbAlpha_->value(), hsbHue_->value(), hsbSaturation_->value(), hsbBrightness_->value());
    setARGB(ColorHandler::AHSVtoARGB(ahsv_));
    setAHSVLabels(ahsv_);
    myColorWheel_->calcCoordsAndUpdate(ahsv_);  // FastRoute: keep color() current without a paint
    update();
}

void ColorChooser::handleARGBScroll() {
    changeType_ = ChangeStyle::ARGB;
    argb_ = ColorHandler::ARGB(hsbAlpha_->value(), hsbRed_->value(), hsbGreen_->value(), hsbBlue_->value());
    setAHSV(ColorHandler::ARGBtoAHSV(argb_));
    setARGBLabels(argb_);
    myColorWheel_->calcCoordsAndUpdate(ColorHandler::ARGBtoAHSV(argb_));  // FastRoute: see handleHSVScroll
    update();
}

}  // namespace fr::ui
