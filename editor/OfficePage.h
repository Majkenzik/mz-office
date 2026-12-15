#pragma once

#include <QFile>
#include <QImage>
#include <QJsonObject>
#include <QQuickItem>
#include <QTemporaryDir>
#include <QTimer>
#include <memory>

namespace lok { class Office; class Document; }
class PdfDocument;

class OfficePage : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(QString fileName READ fileName NOTIFY fileChanged)
    Q_PROPERTY(QVariantList headings READ headings NOTIFY headingsChanged)
    Q_PROPERTY(QString title READ title NOTIFY fileChanged)
    Q_PROPERTY(QString format READ format NOTIFY fileChanged)
    Q_PROPERTY(bool modified READ modified NOTIFY modifiedChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY fileChanged)
    Q_PROPERTY(bool sheet READ sheet NOTIFY fileChanged)
    Q_PROPERTY(bool pdf READ pdf NOTIFY fileChanged)
    Q_PROPERTY(bool canSave READ canSave NOTIFY fileChanged)
    Q_PROPERTY(QRectF viewport READ viewport WRITE setViewport NOTIFY viewportChanged)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged)
    Q_PROPERTY(int pageCount READ pageCount NOTIFY pagesChanged)
    Q_PROPERTY(int pageNumber READ pageNumber NOTIFY pageNumberChanged)
    Q_PROPERTY(qreal paperWidth READ paperWidth NOTIFY pagesChanged)
    Q_PROPERTY(QRectF caret READ caret NOTIFY caretChanged)
    Q_PROPERTY(bool caretVisible READ caretVisible NOTIFY caretVisibleChanged)
    Q_PROPERTY(QList<QRectF> highlights READ selection NOTIFY selectionChanged)
    Q_PROPERTY(QList<QRectF> visibleHighlights READ visibleHighlights NOTIFY visibleHighlightsChanged)
    Q_PROPERTY(QVariantMap tools READ tools NOTIFY toolsChanged)
    Q_PROPERTY(QString address READ address NOTIFY cellChanged)
    Q_PROPERTY(QString formula READ formula NOTIFY cellChanged)
    Q_PROPERTY(QStringList sheets READ sheets NOTIFY tabsChanged)
    Q_PROPERTY(int currentSheet READ currentSheet NOTIFY tabsChanged)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY headersChanged)
    Q_PROPERTY(QVariantList columns READ columns NOTIFY headersChanged)
    Q_PROPERTY(QVariantList annotations READ annotations NOTIFY annotationsChanged)
    Q_PROPERTY(bool canAnnotate READ canAnnotate NOTIFY fileChanged)

public:
    explicit OfficePage(QQuickItem *parent = nullptr);
    ~OfficePage() override;
    QString fileName() const { return m_file; }
    QVariantList headings() const { return m_headings; }
    Q_INVOKABLE bool goToHeading(int index);
    QString title() const { return m_title; }
    QString format() const { return m_format; }
    bool ready() const { return bool(m_doc) || pdf(); }
    bool sheet() const { return m_sheet; }
    bool pdf() const { return bool(m_pdf); }
    bool canSave() const { return !m_file.isEmpty() && !m_hash.isEmpty(); }
    bool modified() const { return m_modified; }
    qreal zoom() const { return m_zoom; }
    void setZoom(qreal value);
    QRectF viewport() const { return m_viewport; }
    void setViewport(const QRectF &rect);
    int pageCount() const { return m_pages.size(); }
    int pageNumber() const { return m_index + 1; }
    qreal paperWidth() const;
    Q_INVOKABLE void turnPage(int step);
    Q_INVOKABLE bool goToPage(int number);
    Q_INVOKABLE QRectF paper(int number) const;
    Q_INVOKABLE bool onPaper(const QPointF &point) const;
    Q_INVOKABLE void findText(const QString &text, bool backward, bool matchCase = false, bool words = false);
    Q_INVOKABLE bool replaceAll(const QString &text, const QString &replacement, bool matchCase, bool words);
    Q_INVOKABLE bool replaceSelection(const QString &text, const QString &replacement, bool matchCase);
    QRectF caret() const;
    bool caretVisible() const { return sheet() || (hasActiveFocus() && m_blink && m_cursorVisible && m_selection.isEmpty()); }
    QVariantMap tools() const { return m_tools; }
    Q_INVOKABLE QString selectedText() const;
    QList<QRectF> selection() const;
    QList<QRectF> visibleHighlights() const;
    Q_INVOKABLE QStringList files() const;
    Q_INVOKABLE QStringList drafts() const;
    Q_INVOKABLE bool open(const QString &name);
    Q_INVOKABLE bool saveCopy(const QString &name, const QString &format);
#ifdef Q_OS_MACOS
    // Deliberately not invokable from QML. Only the native picker supplies a path.
    bool saveSelectedCopy(const QString &path, const QString &format);
#endif
    Q_INVOKABLE bool save();
    Q_INVOKABLE bool checkpoint();
    Q_INVOKABLE void discardDraft();
    Q_INVOKABLE void command(const QString &name);
    Q_INVOKABLE void apply(const QString &action, const QString &value);
    Q_INVOKABLE void insertPicture();
    Q_INVOKABLE void insertTable(int rows, int columns);
    Q_INVOKABLE void insert(const QString &text);
    Q_INVOKABLE void typeSlash(const QString &query);

    QString address() const { return m_address; }
    QString formula() const { return m_formula; }
    QStringList sheets() const { return m_tabs; }
    int currentSheet() const { return m_tab; }
    QVariantList rows() const { return m_rows; }
    QVariantList columns() const { return m_columns; }
    Q_INVOKABLE void setSheet(int number);
    Q_INVOKABLE void addSheet();
    Q_INVOKABLE QString renameSheet(const QString &name);
    Q_INVOKABLE void fillRange(bool down);
    Q_INVOKABLE void autoSum();
    Q_INVOKABLE bool goTo(const QString &reference);
    Q_INVOKABLE bool setCell(const QString &value, int direction, bool edit = true);

    QVariantList annotations() const;
    bool canAnnotate() const;
    Q_INVOKABLE void annotate(const QRectF &area, const QString &text, bool highlight);
    Q_INVOKABLE void removeAnnotation(int index);
    Q_INVOKABLE bool replacePdf(const QString &before, const QString &after);
    Q_INVOKABLE void copyPdf(const QRectF &area);

signals:
    void rasterized(qint64 pixels);
    void fileChanged();
    void headingsChanged();
    void opened();
    void modifiedChanged();
    void zoomChanged();
    void viewportChanged();
    void pagesChanged();
    void pageNumberChanged();
    void scrollTo(qreal x, qreal y);
    void revealCaret();
    void caretChanged();
    void caretVisibleChanged();
    void selectionChanged();
    void visibleHighlightsChanged();
    void toolsChanged();
    void problem(const QString &message);
    void saved(const QString &fileName);
    void searchResult(const QString &term, bool found);
    void cellChanged();
    void tabsChanged();
    void headersChanged();
    void slashRequested();
    void editCell(const QString &start, bool replace);
    void annotationsChanged();
    void checkpointSaved();
    void copied();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
    void updatePolish() override;
    void keyPressEvent(QKeyEvent *event) override;
    void inputMethodEvent(QInputMethodEvent *event) override;
    QVariant inputMethodQuery(Qt::InputMethodQuery query) const override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseDoubleClickEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
    struct DocumentEvents;
#ifdef Q_OS_MACOS
    static void prepareMacTextServices();
#endif
    bool finishInput();
    enum class FormulaState { Any, Suggestion, Empty };
    bool syncSheet(FormulaState expected = FormulaState::Any);
    static void callback(int type, const char *payload, void *context);
    void handleEvent(int type, const QByteArray &payload);
    bool sheetEvent(int type, const QByteArray &payload);
    void refreshTabs();
    void updateHeaders();
    void resizeSheet();
    void closeDocument();
    void updatePage();
    void setPageIndex(int index);
    int viewPage(qreal y) const;
    int cursorPage() const;
    int pdfArea(const QRectF &area, QRectF &relative) const;
    void mouse(QMouseEvent *event, int type, int clicks);
    void key(int character, int code);
    void changed();
    void pastePicture(QImage image);
    void dispatch(const QString &name, const QJsonObject &args = {}, bool edit = true);
    bool writeFile(const QString &path, const QString &format, QVariantList &outline);
    bool publish(const QString &name, const QString &format, bool overwrite, const QString &directory = {});
    QRectF local(const QRectF &rect, int index) const;
    QList<QRectF> mappedSelection(int from, int to) const;
    void blinkReset();

    QTemporaryDir m_profile;
    std::unique_ptr<lok::Office> m_office;
    std::unique_ptr<DocumentEvents> m_events;
    std::unique_ptr<lok::Document> m_doc;
    std::unique_ptr<QTemporaryDir> m_work;
    std::unique_ptr<PdfDocument> m_pdf;
    QString m_title, m_format, m_file, m_draft, m_targetDirectory;
    QByteArray m_hash;
    std::unique_ptr<QFile> m_lease;
    bool m_modified = false, m_pending = false;
    bool m_slashBoundary = true;
    QVariantMap m_tools;
    QVariantList m_headings;
    // Engine rectangles are in twips. Visual frames are in logical Qt pixels.
    QList<QRectF> m_pages, m_frames, m_selection;
    qreal m_paperWidth = 0;
    int m_pdfMatch = -1;
    QRectF m_cursor;
    int m_index = 0;
    int m_clicks = 1;
    qreal m_zoom = 1;
    bool m_blink = true;
    bool m_cursorVisible = true;
    QRectF m_viewport, m_renderArea;
    struct Tile { QRectF paper, target; QImage pixels; };
    QList<Tile> m_tiles;
    bool m_dragging = false;
    bool m_newPixels = false;
    QTimer m_refresh, m_blinkTimer, m_checkpoint;

    bool m_sheet = false;
    QString m_address, m_formula;
    QString m_requestedTab, m_requestedAddress;
    int m_tab = 0;
    QStringList m_tabs;
    QVariantList m_columns, m_rows;
};
