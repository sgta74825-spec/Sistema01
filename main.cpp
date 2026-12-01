#include <QApplication>
#include <QDialog>
#include <QMainWindow>
#include <QWidget>
#include <QListWidget>
#include <QStackedWidget>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QSpinBox>
#include <QDoubleSpinBox>
#include <QPushButton>
#include <QTableWidget>
#include <QHeaderView>
#include <QStyledItemDelegate>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QMessageBox>
#include <QSoundEffect>
#include <QSlider>
#include <QUrl>
#include <QTimer>
#include <QPainter>
#include <QPainterPath>
#include <QLinearGradient>
#include <QRadialGradient>
#include <QPointF>
#include <QRectF>
#include <QProgressBar>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QSqlError>
#include <QVariant>
#include <QString>
#include <QList>
#include <cmath>
#include <vector>

// ==========================================
// 1. MODELOS (POO: Herencia y Encapsulamiento)
// ==========================================
class Persona {
protected:
    int id;
    QString nombre;
    QString telefono;

public:
    Persona(int id = 0, const QString& nombre = "", const QString& telefono = "")
        : id(id), nombre(nombre), telefono(telefono) {}

    virtual ~Persona() = default;

    int getId() const { return id; }
    QString getNombre() const { return nombre; }
    QString getTelefono() const { return telefono; }
};

class Proveedor : public Persona {
private:
    QString rnc;
    QString empresa;

public:
    Proveedor(int id = 0, const QString& nombre = "", const QString& telefono = "",
              const QString& rnc = "", const QString& empresa = "")
        : Persona(id, nombre, telefono), rnc(rnc), empresa(empresa) {}

    QString getRnc() const { return rnc; }
    QString getEmpresa() const { return empresa; }
};

class Producto {
private:
    int id;
    QString codigo;
    QString nombre;
    double costoUnitario;
    int stock;

public:
    Producto(int id = 0, const QString& codigo = "", const QString& nombre = "",
             double costoUnitario = 0.0, int stock = 0)
        : id(id), codigo(codigo), nombre(nombre), costoUnitario(costoUnitario), stock(stock) {}

    int getId() const { return id; }
    QString getCodigo() const { return codigo; }
    QString getNombre() const { return nombre; }
    double getCostoUnitario() const { return costoUnitario; }
    int getStock() const { return stock; }
};

struct DetalleOrden {
    int productoId;
    QString nombreProducto;
    int cantidad;
    double costoUnitario;
};

class OrdenCompra {
private:
    int id;
    QString codigoOrden;
    int proveedorId;
    QString estado;
    std::vector<DetalleOrden> detalles;
    static constexpr double TASA_ITBIS = 0.18;

public:
    OrdenCompra(int id = 0, const QString& codigo = "", int provId = 0, const QString& estado = "Pendiente")
        : id(id), codigoOrden(codigo), proveedorId(provId), estado(estado) {}

    void agregarDetalle(const DetalleOrden& item) {
        detalles.push_back(item);
    }

    double calcularSubtotal() const {
        double sub = 0.0;
        for (const auto& item : detalles) {
            sub += item.cantidad * item.costoUnitario;
        }
        return sub;
    }

    double calcularImpuesto() const {
        return calcularSubtotal() * TASA_ITBIS;
    }

    double calcularTotal() const {
        return calcularSubtotal() + calcularImpuesto();
    }

    QString getCodigoOrden() const { return codigoOrden; }
    int getProveedorId() const { return proveedorId; }
    QString getEstado() const { return estado; }
    const std::vector<DetalleOrden>& getDetalles() const { return detalles; }
};

// ==========================================
// 2. BASE DE DATOS SQLITE Y OPERACIONES
// ==========================================
struct ResumenOrden {
    int id;
    int proveedorId;
    QString codigo;
    QString proveedor;
    double subtotal;
    double itbis;
    double total;
    QString estado;
};

struct ReporteProveedor {
    QString empresa;
    int cantidadOrdenes;
    double totalComprado;
};

class DatabaseManager {
private:
    QSqlDatabase db;

    bool crearTablas() {
        QSqlQuery q;
        if (!q.exec("CREATE TABLE IF NOT EXISTS proveedores ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                    "nombre TEXT, telefono TEXT, rnc TEXT UNIQUE NOT NULL, empresa TEXT NOT NULL)")) return false;
        if (!q.exec("CREATE TABLE IF NOT EXISTS productos ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                    "codigo TEXT UNIQUE NOT NULL, nombre TEXT NOT NULL, "
                    "costo_unitario REAL NOT NULL, stock INTEGER DEFAULT 0)")) return false;
        if (!q.exec("CREATE TABLE IF NOT EXISTS ordenes_compra ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT, "
                    "codigo TEXT UNIQUE NOT NULL, proveedor_id INTEGER NOT NULL, "
                    "subtotal REAL, itbis REAL, total REAL, estado TEXT NOT NULL)")) return false;
        if (!q.exec("CREATE TABLE IF NOT EXISTS detalle_orden ("
                    "id INTEGER PRIMARY KEY AUTOINCREMENT, orden_id INTEGER NOT NULL, "
                    "producto_id INTEGER NOT NULL, cantidad INTEGER NOT NULL, costo_unitario REAL NOT NULL)")) return false;
        return true;
    }

    void insertarDatosDemo() {
        QSqlQuery check("SELECT COUNT(*) FROM proveedores");
        if (check.next() && check.value(0).toInt() > 0) return;

        agregarProveedor(Proveedor(0, "Carlos Mendez", "809-555-0101", "101-88990-1", "Distribuidora Caribe SRL"));
        agregarProveedor(Proveedor(0, "Ana Gomez", "809-555-0202", "130-44556-2", "Suministros Tecnicos RD"));
        agregarProveedor(Proveedor(0, "Luis Perez", "829-555-0303", "101-22334-3", "Importadora del Este"));

        agregarProducto(Producto(0, "PROD-01", "Monitor LED 24", 6500.0, 12));
        agregarProducto(Producto(0, "PROD-02", "Teclado USB", 1800.0, 25));
        agregarProducto(Producto(0, "PROD-03", "Resma Papel 8.5x11", 320.0, 50));

        OrdenCompra oc1(0, "OC-001", 1, "Pendiente");
        oc1.agregarDetalle({1, "Monitor LED 24", 2, 6500.0});
        crearOrdenCompra(oc1);

        OrdenCompra oc2(0, "OC-002", 2, "Pendiente");
        oc2.agregarDetalle({2, "Teclado USB", 4, 1800.0});
        crearOrdenCompra(oc2);
        recibirMercancia(2);
    }

public:
    bool inicializar(const QString& ruta = "compras_proveedores.db") {
        db = QSqlDatabase::addDatabase("QSQLITE");
        db.setDatabaseName(ruta);
        if (!db.open()) return false;
        if (!crearTablas()) return false;
        insertarDatosDemo();
        return true;
    }

    bool agregarProveedor(const Proveedor& p) {
        if (p.getEmpresa().trimmed().isEmpty() || p.getRnc().trimmed().isEmpty()) return false;
        QSqlQuery q;
        q.prepare("INSERT INTO proveedores (nombre, telefono, rnc, empresa) VALUES (:n, :t, :r, :e)");
        q.bindValue(":n", p.getNombre());
        q.bindValue(":t", p.getTelefono());
        q.bindValue(":r", p.getRnc());
        q.bindValue(":e", p.getEmpresa());
        return q.exec();
    }

    bool actualizarProveedor(int id, const Proveedor& p) {
        if (id <= 0 || p.getEmpresa().trimmed().isEmpty() || p.getRnc().trimmed().isEmpty()) return false;
        QSqlQuery q;
        q.prepare("UPDATE proveedores SET nombre = :n, telefono = :t, rnc = :r, empresa = :e WHERE id = :id");
        q.bindValue(":n", p.getNombre());
        q.bindValue(":t", p.getTelefono());
        q.bindValue(":r", p.getRnc());
        q.bindValue(":e", p.getEmpresa());
        q.bindValue(":id", id);
        return q.exec() && q.numRowsAffected() == 1;
    }

    QList<Proveedor> obtenerProveedores() {
        QList<Proveedor> lista;
        QSqlQuery q("SELECT id, nombre, telefono, rnc, empresa FROM proveedores");
        while (q.next()) {
            lista.append(Proveedor(q.value(0).toInt(), q.value(1).toString(),
                                   q.value(2).toString(), q.value(3).toString(), q.value(4).toString()));
        }
        return lista;
    }

    bool agregarProducto(const Producto& prod) {
        if (prod.getCodigo().trimmed().isEmpty() || prod.getNombre().trimmed().isEmpty()
            || prod.getCostoUnitario() <= 0.0 || prod.getStock() < 0) {
            return false;
        }
        QSqlQuery q;
        q.prepare("INSERT INTO productos (codigo, nombre, costo_unitario, stock) VALUES (:c, :n, :cu, :s)");
        q.bindValue(":c", prod.getCodigo());
        q.bindValue(":n", prod.getNombre());
        q.bindValue(":cu", prod.getCostoUnitario());
        q.bindValue(":s", prod.getStock());
        return q.exec();
    }

    bool actualizarProducto(int id, const Producto& prod) {
        if (id <= 0 || prod.getCodigo().trimmed().isEmpty() || prod.getNombre().trimmed().isEmpty()
            || prod.getCostoUnitario() <= 0.0 || prod.getStock() < 0) {
            return false;
        }
        QSqlQuery q;
        q.prepare("UPDATE productos SET codigo = :c, nombre = :n, costo_unitario = :cu, stock = :s WHERE id = :id");
        q.bindValue(":c", prod.getCodigo());
        q.bindValue(":n", prod.getNombre());
        q.bindValue(":cu", prod.getCostoUnitario());
        q.bindValue(":s", prod.getStock());
        q.bindValue(":id", id);
        return q.exec() && q.numRowsAffected() == 1;
    }

    QList<Producto> obtenerProductos() {
        QList<Producto> lista;
        QSqlQuery q("SELECT id, codigo, nombre, costo_unitario, stock FROM productos");
        while (q.next()) {
            lista.append(Producto(q.value(0).toInt(), q.value(1).toString(),
                                  q.value(2).toString(), q.value(3).toDouble(), q.value(4).toInt()));
        }
        return lista;
    }

    bool crearOrdenCompra(const OrdenCompra& orden) {
        if (orden.getDetalles().empty() || orden.getProveedorId() <= 0
            || orden.getCodigoOrden().trimmed().isEmpty()) {
            return false;
        }
        if (!db.transaction()) return false;

        QSqlQuery proveedor(db);
        proveedor.prepare("SELECT 1 FROM proveedores WHERE id = :id");
        proveedor.bindValue(":id", orden.getProveedorId());
        if (!proveedor.exec() || !proveedor.next()) {
            db.rollback();
            return false;
        }
        proveedor.finish();

        QSqlQuery q;
        q.prepare("INSERT INTO ordenes_compra (codigo, proveedor_id, subtotal, itbis, total, estado) "
                  "VALUES (:cod, :pid, :sub, :itbis, :tot, :est)");
        q.bindValue(":cod", orden.getCodigoOrden());
        q.bindValue(":pid", orden.getProveedorId());
        q.bindValue(":sub", orden.calcularSubtotal());
        q.bindValue(":itbis", orden.calcularImpuesto());
        q.bindValue(":tot", orden.calcularTotal());
        q.bindValue(":est", orden.getEstado());
        if (!q.exec()) {
            db.rollback();
            return false;
        }

        int ordenId = q.lastInsertId().toInt();
        if (ordenId <= 0) {
            db.rollback();
            return false;
        }

        for (const auto& det : orden.getDetalles()) {
            if (det.productoId <= 0 || det.cantidad <= 0 || det.costoUnitario < 0.0) {
                db.rollback();
                return false;
            }
            QSqlQuery producto(db);
            producto.prepare("SELECT 1 FROM productos WHERE id = :id");
            producto.bindValue(":id", det.productoId);
            if (!producto.exec() || !producto.next()) {
                db.rollback();
                return false;
            }
            producto.finish();
            QSqlQuery qd;
            qd.prepare("INSERT INTO detalle_orden (orden_id, producto_id, cantidad, costo_unitario) "
                       "VALUES (:oid, :pid, :cant, :cu)");
            qd.bindValue(":oid", ordenId);
            qd.bindValue(":pid", det.productoId);
            qd.bindValue(":cant", det.cantidad);
            qd.bindValue(":cu", det.costoUnitario);
            if (!qd.exec()) {
                db.rollback();
                return false;
            }
        }
        if (!db.commit()) {
            db.rollback();
            return false;
        }
        return true;
    }

    bool recibirMercancia(int ordenId) {
        if (!db.transaction()) return false;

        QSqlQuery chk;
        chk.prepare("SELECT estado FROM ordenes_compra WHERE id = :id");
        chk.bindValue(":id", ordenId);
        if (!chk.exec() || !chk.next() || chk.value(0).toString() != "Pendiente") {
            db.rollback();
            return false;
        }

        QSqlQuery det;
        det.prepare("SELECT producto_id, cantidad FROM detalle_orden WHERE orden_id = :oid");
        det.bindValue(":oid", ordenId);
        if (!det.exec()) {
            db.rollback();
            return false;
        }

        QList<QPair<int, int>> detalles;
        while (det.next()) {
            detalles.append(qMakePair(det.value(0).toInt(), det.value(1).toInt()));
        }
        if (det.lastError().isValid() || detalles.isEmpty()) {
            db.rollback();
            return false;
        }
        det.finish();

        for (const auto& detalle : detalles) {
            QSqlQuery upd;
            upd.prepare("UPDATE productos SET stock = stock + :cant WHERE id = :pid");
            upd.bindValue(":cant", detalle.second);
            upd.bindValue(":pid", detalle.first);
            if (!upd.exec() || upd.numRowsAffected() != 1) {
                db.rollback();
                return false;
            }
        }

        QSqlQuery fin;
        fin.prepare("UPDATE ordenes_compra SET estado = 'Recibida' WHERE id = :id AND estado = 'Pendiente'");
        fin.bindValue(":id", ordenId);
        if (!fin.exec() || fin.numRowsAffected() != 1 || !db.commit()) {
            db.rollback();
            return false;
        }
        return true;
    }

    bool cambiarEstadoOrden(int ordenId, const QString& nuevoEstado) {
        if (nuevoEstado != "Pendiente" && nuevoEstado != "Cancelada") return false;
        QSqlQuery q;
        q.prepare("UPDATE ordenes_compra SET estado = :est "
                  "WHERE id = :id AND estado IN ('Pendiente', 'Cancelada')");
        q.bindValue(":est", nuevoEstado);
        q.bindValue(":id", ordenId);
        return q.exec() && q.numRowsAffected() == 1;
    }

    bool obtenerDetalleOrden(int ordenId, DetalleOrden& detalle) {
        QSqlQuery q;
        q.prepare("SELECT d.producto_id, p.nombre, d.cantidad, d.costo_unitario "
                  "FROM detalle_orden d LEFT JOIN productos p ON p.id = d.producto_id "
                  "WHERE d.orden_id = :id ORDER BY d.id LIMIT 1");
        q.bindValue(":id", ordenId);
        if (!q.exec() || !q.next()) return false;
        detalle = {q.value(0).toInt(), q.value(1).toString(), q.value(2).toInt(), q.value(3).toDouble()};
        return true;
    }

    bool actualizarOrdenCompra(int ordenId, const QString& codigo, int proveedorId,
                               int productoId, int cantidad) {
        if (codigo.trimmed().isEmpty() || proveedorId <= 0 || productoId <= 0 || cantidad <= 0
            || !db.transaction()) {
            return false;
        }

        QSqlQuery estado;
        estado.prepare("SELECT estado FROM ordenes_compra WHERE id = :id");
        estado.bindValue(":id", ordenId);
        if (!estado.exec() || !estado.next() || estado.value(0).toString() == "Recibida") {
            db.rollback();
            return false;
        }
        estado.finish();

        QSqlQuery proveedor;
        proveedor.prepare("SELECT 1 FROM proveedores WHERE id = :id");
        proveedor.bindValue(":id", proveedorId);
        if (!proveedor.exec() || !proveedor.next()) {
            db.rollback();
            return false;
        }
        proveedor.finish();

        QSqlQuery producto;
        producto.prepare("SELECT costo_unitario FROM productos WHERE id = :id");
        producto.bindValue(":id", productoId);
        if (!producto.exec() || !producto.next()) {
            db.rollback();
            return false;
        }
        const double costoUnitario = producto.value(0).toDouble();
        producto.finish();
        const double subtotal = cantidad * costoUnitario;
        const double itbis = subtotal * 0.18;

        QSqlQuery actualizar;
        actualizar.prepare("UPDATE ordenes_compra SET codigo = :codigo, proveedor_id = :proveedor, "
                           "subtotal = :subtotal, itbis = :itbis, total = :total "
                           "WHERE id = :id AND estado != 'Recibida'");
        actualizar.bindValue(":codigo", codigo.trimmed());
        actualizar.bindValue(":proveedor", proveedorId);
        actualizar.bindValue(":subtotal", subtotal);
        actualizar.bindValue(":itbis", itbis);
        actualizar.bindValue(":total", subtotal + itbis);
        actualizar.bindValue(":id", ordenId);
        if (!actualizar.exec() || actualizar.numRowsAffected() != 1) {
            db.rollback();
            return false;
        }

        QSqlQuery borrar;
        borrar.prepare("DELETE FROM detalle_orden WHERE orden_id = :id");
        borrar.bindValue(":id", ordenId);
        if (!borrar.exec()) {
            db.rollback();
            return false;
        }

        QSqlQuery detalle;
        detalle.prepare("INSERT INTO detalle_orden (orden_id, producto_id, cantidad, costo_unitario) "
                        "VALUES (:orden, :producto, :cantidad, :costo)");
        detalle.bindValue(":orden", ordenId);
        detalle.bindValue(":producto", productoId);
        detalle.bindValue(":cantidad", cantidad);
        detalle.bindValue(":costo", costoUnitario);
        if (!detalle.exec() || !db.commit()) {
            db.rollback();
            return false;
        }
        return true;
    }

    QList<ResumenOrden> obtenerOrdenes() {
        QList<ResumenOrden> lista;
        QSqlQuery q("SELECT o.id, o.proveedor_id, o.codigo, p.empresa, o.subtotal, o.itbis, o.total, o.estado "
                    "FROM ordenes_compra o JOIN proveedores p ON o.proveedor_id = p.id ORDER BY o.id DESC");
        while (q.next()) {
            lista.append({q.value(0).toInt(), q.value(1).toInt(), q.value(2).toString(), q.value(3).toString(),
                          q.value(4).toDouble(), q.value(5).toDouble(), q.value(6).toDouble(), q.value(7).toString()});
        }
        return lista;
    }

    double obtenerTotalCompras() {
        QSqlQuery q("SELECT SUM(total) FROM ordenes_compra");
        return (q.next()) ? q.value(0).toDouble() : 0.0;
    }

    int obtenerPendientes() {
        QSqlQuery q("SELECT COUNT(*) FROM ordenes_compra WHERE estado = 'Pendiente'");
        return (q.next()) ? q.value(0).toInt() : 0;
    }

    QList<ReporteProveedor> obtenerComprasPorProveedor() {
        QList<ReporteProveedor> lista;
        QSqlQuery q("SELECT p.empresa, COUNT(o.id), COALESCE(SUM(o.total), 0) "
                    "FROM proveedores p LEFT JOIN ordenes_compra o ON p.id = o.proveedor_id "
                    "GROUP BY p.id, p.empresa ORDER BY SUM(o.total) DESC");
        while (q.next()) {
            lista.append({q.value(0).toString(), q.value(1).toInt(), q.value(2).toDouble()});
        }
        return lista;
    }
};

// ==========================================
// 3. LOGIN ANIMADO (COMPRAS Y PROVEEDORES)
// ==========================================
class PanelAnimadoLogin : public QWidget {
    Q_OBJECT
private:
    double fase = 0.0;
    QTimer* timer;

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QLinearGradient grad(0, 0, width(), height());
        grad.setColorAt(0.0, QColor("#071318"));
        grad.setColorAt(0.55, QColor("#0B292E"));
        grad.setColorAt(1.0, QColor("#064E3B"));
        p.fillRect(rect(), grad);

        // Cuadrícula sutil
        p.setPen(QColor(16, 185, 129, 22));
        for (int x = 0; x < width(); x += 28) p.drawLine(x, 0, x, height());
        for (int y = 0; y < height(); y += 28) p.drawLine(0, y, width(), y);

        // Orbes en movimiento
        for (int i = 0; i < 4; ++i) {
            double ang = fase + i * 1.57;
            int cx = width() / 2 + static_cast<int>(std::cos(ang) * 70);
            int cy = height() / 2 + static_cast<int>(std::sin(ang * 1.25) * 95);
            int r = 42 + (i % 2) * 20;

            QRadialGradient orb(cx, cy, r);
            orb.setColorAt(0.0, QColor(16, 185, 129, 130));
            orb.setColorAt(1.0, QColor(16, 185, 129, 0));
            p.setBrush(orb);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPoint(cx, cy), r, r);
        }

        // Anillo orbital central en movimiento
        int midX = width() / 2;
        int midY = height() / 2 - 6;
        p.setPen(QPen(QColor(52, 211, 153, 85), 2));
        p.setBrush(QColor(11, 41, 46, 160));
        p.drawEllipse(QPoint(midX, midY), 54, 54);

        double px = midX + std::cos(fase * 1.8) * 54;
        double py = midY + std::sin(fase * 1.8) * 54;
        p.setBrush(QColor("#34D399"));
        p.setPen(Qt::NoPen);
        p.drawEllipse(QPointF(px, py), 5, 5);

        // Ondas inferiores
        for (int w = 0; w < 3; ++w) {
            QPainterPath path;
            double baseY = height() * 0.72 + w * 22;
            path.moveTo(0, height());
            for (int x = 0; x <= width(); x += 10) {
                double y = baseY + std::sin(x * 0.025 + fase * (1.2 + w * 0.25) + w) * 12;
                path.lineTo(x, y);
            }
            path.lineTo(width(), height());
            path.closeSubpath();
            p.setBrush(QColor(16, 185, 129, 26 + w * 14));
            p.drawPath(path);
        }

        p.setPen(QColor("#ECFDF5"));
        p.setFont(QFont("Segoe UI", 14, QFont::Bold));
        p.drawText(QRect(22, 28, width() - 44, 34), Qt::AlignLeft, "COMPRAS Y PROVEEDORES");

        p.setPen(QColor("#A7F3D0"));
        p.setFont(QFont("Segoe UI", 9));
        p.drawText(QRect(22, 58, width() - 44, 36), Qt::TextWordWrap,
                   "Órdenes • Recepción • Stock • ITBIS");

        p.setPen(QColor("#F0FDF4"));
        p.setFont(QFont("Segoe UI", 11, QFont::Bold));
        p.drawText(QRect(16, height() - 78, width() - 32, 24), Qt::AlignCenter, "TODO BAJO CONTROL");

        p.setPen(QColor("#6EE7B7"));
        p.setFont(QFont("Segoe UI", 8));
        p.drawText(QRect(16, height() - 52, width() - 32, 32), Qt::AlignCenter,
                   "Norvis Antonio Ruiz Torres • 2025-3100231");
    }

public:
    explicit PanelAnimadoLogin(QWidget* parent = nullptr) : QWidget(parent) {
        setFixedWidth(255);
        timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this]() {
            fase += 0.045;
            update();
        });
        timer->start(25);
    }
};

class LoginDialog : public QDialog {
    Q_OBJECT
private:
    QLineEdit* txtUsuario;
    QLineEdit* txtClave;
    QLabel* lblMsg;

public:
    explicit LoginDialog(QWidget* parent = nullptr) : QDialog(parent) {
        setWindowTitle("Compras y Proveedores • Acceso");
        setFixedSize(680, 420);
        setStyleSheet(
            "QDialog { background-color: #090E1A; color: #F8FAFC; font-family: 'Segoe UI'; }"
            "QLineEdit { background: #131C2E; border: 1px solid #26354F; border-radius: 8px; padding: 10px 12px; color: #F8FAFC; font-size: 13px; }"
            "QLineEdit:focus { border: 1px solid #10B981; }"
        );

        auto* lay = new QHBoxLayout(this);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(0);

        auto* anim = new PanelAnimadoLogin(this);
        auto* musica = new QSoundEffect(this);
        musica->setSource(QUrl("qrc:/audio/login_ambient.wav"));
        musica->setLoopCount(QSoundEffect::Infinite);
        musica->setVolume(0.18f);
        musica->play();

        auto* der = new QWidget(this);
        auto* dlay = new QVBoxLayout(der);
        dlay->setContentsMargins(40, 30, 40, 30);
        dlay->setSpacing(10);

        auto* tag = new QLabel("GESTIÓN DE ABASTECIMIENTO");
        tag->setStyleSheet("color: #10B981; font-size: 10px; font-weight: bold; letter-spacing: 1px;");

        auto* titulo = new QLabel("Iniciar Sesión");
        titulo->setStyleSheet("color: #F8FAFC; font-size: 22px; font-weight: bold;");

        auto* sub = new QLabel("Ingresa para administrar proveedores, órdenes y stock.");
        sub->setStyleSheet("color: #94A3B8; font-size: 12px; margin-bottom: 6px;");

        auto* lblU = new QLabel("USUARIO");
        lblU->setStyleSheet("color: #CBD5E1; font-size: 10px; font-weight: bold;");
        txtUsuario = new QLineEdit("admin");

        auto* lblP = new QLabel("CONTRASEÑA");
        lblP->setStyleSheet("color: #CBD5E1; font-size: 10px; font-weight: bold;");
        txtClave = new QLineEdit("1234");
        txtClave->setEchoMode(QLineEdit::Password);

        lblMsg = new QLabel("Acceso demo: admin / 1234");
        lblMsg->setStyleSheet("color: #34D399; font-size: 11px;");

        auto* audioPanel = new QWidget(der);
        auto* audioLay = new QHBoxLayout(audioPanel);
        audioLay->setContentsMargins(0, 0, 0, 0);
        audioLay->setSpacing(8);

        auto* lblAudioIcon = new QLabel("♫");
        lblAudioIcon->setStyleSheet("color: #6EE7B7; font-size: 17px; font-weight: bold;");
        auto* lblAudio = new QLabel("MÚSICA");
        lblAudio->setStyleSheet("color: #94A3B8; font-size: 9px; font-weight: bold; letter-spacing: 1px;");
        auto* sliderVolumen = new QSlider(Qt::Horizontal);
        sliderVolumen->setRange(0, 100);
        sliderVolumen->setValue(18);
        sliderVolumen->setFixedWidth(112);
        sliderVolumen->setAccessibleName("Volumen de música de fondo");
        sliderVolumen->setToolTip("Ajusta o silencia la música del login");
        sliderVolumen->setStyleSheet(
            "QSlider::groove:horizontal { height: 4px; background: #26354F; border-radius: 2px; }"
            "QSlider::sub-page:horizontal { background: #10B981; border-radius: 2px; }"
            "QSlider::handle:horizontal { width: 13px; margin: -5px 0; border-radius: 6px; background: #A7F3D0; border: 2px solid #059669; }"
        );
        auto* lblVolumen = new QLabel("18%");
        lblVolumen->setFixedWidth(32);
        lblVolumen->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        lblVolumen->setStyleSheet("color: #6EE7B7; font-size: 10px; font-weight: bold;");
        audioLay->addWidget(lblAudioIcon);
        audioLay->addWidget(lblAudio);
        audioLay->addStretch();
        audioLay->addWidget(sliderVolumen);
        audioLay->addWidget(lblVolumen);

        auto* btn = new QPushButton("ENTRAR A COMPRAS Y PROVEEDORES");
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet(
            "QPushButton { background: qlineargradient(x1:0,y1:0,x2:1,y2:0, stop:0 #059669, stop:1 #10B981); "
            "color: white; font-weight: bold; padding: 11px; border-radius: 8px; border: none; font-size: 12px; }"
            "QPushButton:hover { background: #047857; }"
        );

        dlay->addWidget(tag);
        dlay->addWidget(titulo);
        dlay->addWidget(sub);
        dlay->addWidget(lblU);
        dlay->addWidget(txtUsuario);
        dlay->addWidget(lblP);
        dlay->addWidget(txtClave);
        dlay->addWidget(lblMsg);
        dlay->addStretch();
        dlay->addWidget(btn);
        dlay->addWidget(audioPanel, 0, Qt::AlignRight);

        lay->addWidget(anim);
        lay->addWidget(der, 1);

        connect(sliderVolumen, &QSlider::valueChanged, musica, [musica, lblVolumen](int volumen) {
            musica->setVolume(static_cast<float>(volumen) / 100.0f);
            musica->setMuted(volumen == 0);
            lblVolumen->setText(QString("%1%").arg(volumen));
        });
        connect(this, &QDialog::accepted, musica, &QSoundEffect::stop);
        connect(this, &QDialog::rejected, musica, &QSoundEffect::stop);

        connect(btn, &QPushButton::clicked, this, [this]() {
            if (txtUsuario->text().trimmed().isEmpty() || txtClave->text().trimmed().isEmpty()) {
                lblMsg->setStyleSheet("color: #F87171; font-size: 11px;");
                lblMsg->setText("Completa usuario y contraseña.");
                return;
            }
            if (txtUsuario->text() == "admin" && txtClave->text() == "1234") {
                accept();
            } else {
                lblMsg->setStyleSheet("color: #F87171; font-size: 11px;");
                lblMsg->setText("Datos incorrectos. Usa admin / 1234.");
            }
        });
    }
};

// ==========================================
// 4. FONDO ANIMADO PARA LA VENTANA PRINCIPAL
// ==========================================
class LienzoFondoAnimado : public QWidget {
    Q_OBJECT
private:
    double fase = 0.0;
    QTimer* timer;

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QLinearGradient bg(0, 0, width(), height());
        bg.setColorAt(0.0, QColor("#080E1A"));
        bg.setColorAt(0.6, QColor("#0B1626"));
        bg.setColorAt(1.0, QColor("#091E24"));
        p.fillRect(rect(), bg);

        // Luces suaves en movimiento
        for (int i = 0; i < 3; ++i) {
            double ang = fase * 0.7 + i * 2.1;
            int cx = static_cast<int>(width() * 0.55 + std::cos(ang) * (width() * 0.25));
            int cy = static_cast<int>(height() * 0.5 + std::sin(ang * 1.1) * (height() * 0.25));
            int rad = 130 + i * 35;

            QRadialGradient glow(cx, cy, rad);
            glow.setColorAt(0.0, QColor(16, 185, 129, 58));
            glow.setColorAt(1.0, QColor(16, 185, 129, 0));
            p.setBrush(glow);
            p.setPen(Qt::NoPen);
            p.drawEllipse(QPoint(cx, cy), rad, rad);
        }

        // Ondas sutiles de fondo
        for (int w = 0; w < 2; ++w) {
            QPainterPath path;
            double yBase = height() * 0.85 + w * 24;
            path.moveTo(0, height());
            for (int x = 0; x <= width(); x += 18) {
                double y = yBase + std::sin(x * 0.012 + fase + w * 1.4) * 14;
                path.lineTo(x, y);
            }
            path.lineTo(width(), height());
            path.closeSubpath();
            p.setBrush(QColor(16, 185, 129, 24 + w * 12));
            p.setPen(Qt::NoPen);
            p.drawPath(path);
        }
    }

public:
    explicit LienzoFondoAnimado(QWidget* parent = nullptr) : QWidget(parent) {
        timer = new QTimer(this);
        connect(timer, &QTimer::timeout, this, [this]() {
            fase += 0.03;
            update();
        });
        timer->start(30);
    }
};

// ==========================================
// 5. VENTANA PRINCIPAL: COMPRAS Y PROVEEDORES
// ==========================================
class IconoTarjeta : public QWidget {
    Q_OBJECT
public:
    enum class Tipo { Compras, Proveedores, Pendientes, Recibidas };

private:
    Tipo tipo;
    QColor acento;
    double fase = 0.0;
    QTimer* timer;

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        const QPointF centro(width() / 2.0, height() / 2.0);
        QColor tileColor("#101A27");
        QColor edgeColor = acento;
        edgeColor.setAlpha(95);
        p.setPen(QPen(edgeColor, 1));
        p.setBrush(tileColor);
        p.drawRoundedRect(QRectF(2.5, 2.5, width() - 5, height() - 5), 13, 13);

        p.save();
        p.translate(centro);
        p.setPen(QPen(QColor("#D9E7E4"), 1.7, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        p.setBrush(Qt::NoBrush);
        if (tipo == Tipo::Compras) {
            p.drawRoundedRect(QRectF(-11, -15, 22, 30), 3, 3);
            p.drawLine(QPointF(-6, -8), QPointF(6, -8));
            p.drawLine(QPointF(-6, -3), QPointF(6, -3));
            p.drawLine(QPointF(-6, 2), QPointF(3, 2));
            QColor scanColor = acento;
            scanColor.setAlpha(70 + static_cast<int>(75 * (0.5 + 0.5 * std::sin(fase))));
            p.setPen(QPen(scanColor, 2, Qt::SolidLine, Qt::RoundCap));
            const qreal scanY = -7 + (std::sin(fase * 0.7) + 1.0) * 7.0;
            p.drawLine(QPointF(-7, scanY), QPointF(7, scanY));
        } else if (tipo == Tipo::Proveedores) {
            p.drawEllipse(QPointF(0, -8), 4.5, 4.5);
            p.drawEllipse(QPointF(-10, -3), 3.2, 3.2);
            p.drawEllipse(QPointF(10, -3), 3.2, 3.2);
            QPainterPath red;
            red.moveTo(-12, 10);
            red.cubicTo(-12, 2, 12, 2, 12, 10);
            red.moveTo(-17, 9);
            red.cubicTo(-17, 3, -11, 2, -8, 4);
            red.moveTo(8, 4);
            red.cubicTo(11, 2, 17, 3, 17, 9);
            p.drawPath(red);
            p.setPen(Qt::NoPen);
            QColor nodo = acento;
            nodo.setAlpha(120 + static_cast<int>(100 * (0.5 + 0.5 * std::sin(fase))));
            p.setBrush(nodo);
            p.drawEllipse(QPointF(0, 10), 2.2, 2.2);
        } else if (tipo == Tipo::Pendientes) {
            p.drawRoundedRect(QRectF(-11, -15, 22, 30), 3, 3);
            p.drawLine(QPointF(-6, -8), QPointF(6, -8));
            p.drawLine(QPointF(-6, -3), QPointF(4, -3));
            p.setPen(QPen(acento, 1.6));
            p.drawEllipse(QPointF(4, 7), 7, 7);
            p.save();
            p.translate(QPointF(4, 7));
            p.rotate(fase * 16);
            p.drawLine(QPointF(0, 0), QPointF(0, -4));
            p.drawLine(QPointF(0, 0), QPointF(3, 1.5));
            p.restore();
        } else {
            QPainterPath paquete;
            paquete.moveTo(-13, -7);
            paquete.lineTo(0, -14);
            paquete.lineTo(13, -7);
            paquete.lineTo(13, 8);
            paquete.lineTo(0, 15);
            paquete.lineTo(-13, 8);
            paquete.closeSubpath();
            paquete.moveTo(0, -13);
            paquete.lineTo(0, 14);
            paquete.moveTo(-12, -7);
            paquete.lineTo(0, 0);
            paquete.lineTo(12, -7);
            p.drawPath(paquete);
            QColor checkColor("#A7F3D0");
            checkColor.setAlpha(150 + static_cast<int>(100 * (0.5 + 0.5 * std::sin(fase))));
            p.setPen(QPen(checkColor, 2.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.drawLine(QPointF(-5, 3), QPointF(-1, 7));
            p.drawLine(QPointF(-1, 7), QPointF(6, -1));
        }
        p.restore();
    }

public:
    IconoTarjeta(Tipo tipoIcono, const QColor& color, QWidget* parent = nullptr)
        : QWidget(parent), tipo(tipoIcono), acento(color), timer(new QTimer(this)) {
        setFixedSize(52, 52);
        connect(timer, &QTimer::timeout, this, [this]() {
            fase += 0.06;
            update();
        });
        timer->start(75);
    }
};

class FocuslessItemDelegate : public QStyledItemDelegate {
public:
    using QStyledItemDelegate::QStyledItemDelegate;

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        auto itemOption = option;
        itemOption.state &= ~QStyle::State_HasFocus;
        QStyledItemDelegate::paint(painter, itemOption, index);
    }
};

class FlujoAbastecimiento : public QWidget {
    Q_OBJECT
private:
    double fase = 0.0;
    QTimer* timer;

protected:
    void paintEvent(QPaintEvent*) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);

        QLinearGradient fondo(0, 0, width(), height());
        fondo.setColorAt(0.0, QColor("#101B28"));
        fondo.setColorAt(1.0, QColor("#112820"));
        p.setBrush(fondo);
        p.setPen(QPen(QColor("#263848"), 1));
        p.drawRoundedRect(rect().adjusted(1, 1, -1, -1), 12, 12);

        p.setPen(QColor("#A7F3D0"));
        p.setFont(QFont("Segoe UI", 9, QFont::Bold));
        p.drawText(QRect(18, 12, width() - 36, 18), Qt::AlignLeft | Qt::AlignVCenter,
                   "RUTA DE ABASTECIMIENTO");
        p.setPen(QColor("#82949D"));
        p.setFont(QFont("Segoe UI", 8));
        p.drawText(QRect(width() - 130, 12, 112, 18), Qt::AlignRight | Qt::AlignVCenter,
                   "SEGUIMIENTO OPERATIVO");

        const qreal y = 63;
        const qreal left = width() * 0.12;
        const qreal right = width() * 0.88;
        const qreal step = (right - left) / 3.0;
        p.setPen(QPen(QColor("#344654"), 2));
        p.drawLine(QPointF(left, y), QPointF(right, y));

        const qreal progress = std::fmod(fase, 1.0);
        const qreal movingX = left + progress * (right - left);
        p.setPen(QPen(QColor(52, 211, 153, 85), 2));
        p.drawLine(QPointF(left, y), QPointF(movingX, y));
        QRadialGradient glow(QPointF(movingX, y), 13);
        glow.setColorAt(0.0, QColor(110, 231, 183, 210));
        glow.setColorAt(1.0, QColor(16, 185, 129, 0));
        p.setPen(Qt::NoPen);
        p.setBrush(glow);
        p.drawEllipse(QPointF(movingX, y), 13, 13);

        const QString etapas[] = {"Solicitud", "Orden", "Recepción", "Inventario"};
        for (int i = 0; i < 4; ++i) {
            const qreal x = left + i * step;
            const bool activa = std::abs(progress * 3.0 - i) < 0.42;
            QColor borde = activa ? QColor("#6EE7B7") : QColor("#526472");
            p.setPen(QPen(borde, 1.4));
            p.setBrush(QColor("#13232D"));
            p.drawEllipse(QPointF(x, y), 16, 16);
            p.setPen(QPen(QColor("#D9E7E4"), 1.35, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            p.setBrush(Qt::NoBrush);

            if (i == 0) {
                p.drawRoundedRect(QRectF(x - 6, y - 9, 12, 18), 2, 2);
                p.drawLine(QPointF(x - 3, y - 4), QPointF(x + 3, y - 4));
                p.drawLine(QPointF(x - 3, y), QPointF(x + 3, y));
                p.drawLine(QPointF(x - 3, y + 4), QPointF(x + 1, y + 4));
            } else if (i == 1) {
                p.drawRoundedRect(QRectF(x - 7, y - 8, 14, 16), 2, 2);
                p.drawLine(QPointF(x - 4, y - 3), QPointF(x + 4, y - 3));
                p.drawLine(QPointF(x - 4, y + 1), QPointF(x + 4, y + 1));
                p.drawLine(QPointF(x - 4, y + 5), QPointF(x + 1, y + 5));
            } else if (i == 2) {
                p.drawLine(QPointF(x - 8, y - 3), QPointF(x, y - 8));
                p.drawLine(QPointF(x, y - 8), QPointF(x + 8, y - 3));
                p.drawRect(QRectF(x - 7, y - 3, 14, 10));
                p.drawLine(QPointF(x, y - 2), QPointF(x, y + 6));
            } else {
                p.drawLine(QPointF(x - 8, y - 6), QPointF(x + 8, y - 6));
                p.drawLine(QPointF(x - 8, y), QPointF(x + 8, y));
                p.drawLine(QPointF(x - 8, y + 6), QPointF(x + 8, y + 6));
                p.drawRect(QRectF(x - 6, y - 4, 4, 3));
                p.drawRect(QRectF(x + 2, y + 2, 4, 3));
            }

            p.setPen(QColor("#C4D0D2"));
            p.setFont(QFont("Segoe UI", 8, activa ? QFont::DemiBold : QFont::Normal));
            p.drawText(QRectF(x - 58, y + 23, 116, 17), Qt::AlignHCenter | Qt::AlignVCenter, etapas[i]);
        }
    }

public:
    explicit FlujoAbastecimiento(QWidget* parent = nullptr) : QWidget(parent), timer(new QTimer(this)) {
        setFixedHeight(112);
        connect(timer, &QTimer::timeout, this, [this]() {
            fase += 0.0035;
            update();
        });
        timer->start(60);
    }
};

class MainWindow : public QMainWindow {
    Q_OBJECT
private:
    DatabaseManager& db;
    int proveedorEditandoId = 0;
    int productoEditandoId = 0;
    QListWidget* menu;
    QStackedWidget* stack;

    QLabel *lblCompras, *lblProveedores, *lblPendientes, *lblRecibidas;
    QTableWidget* tblInicio;

    QLineEdit *txtProvEmp, *txtProvRnc, *txtProvNom, *txtProvTel;
    QTableWidget* tblProveedores;

    QLineEdit *txtProdCod, *txtProdNom;
    QDoubleSpinBox* spnProdCosto;
    QSpinBox* spnProdStock;
    QTableWidget* tblProductos;

    QLineEdit* txtOrdCod;
    QComboBox *cmbOrdProv, *cmbOrdProd;
    QSpinBox* spnOrdCant;
    QLabel* lblCalc;
    QTableWidget* tblOrdenes;

    QComboBox *cmbRecOrden, *cmbEstOrden, *cmbNuevoEstado;
    QTableWidget* tblRecepcion;

    QTableWidget* tblReportes;

    QWidget* crearTarjeta(const QString& acento, IconoTarjeta::Tipo tipoIcono,
                          QLabel*& valLbl, const QString& titulo, const QString& inicial) {
        auto* card = new QWidget();
        card->setObjectName("summaryCard");
        card->setStyleSheet(QString(
            "QWidget#summaryCard { background: rgba(15, 23, 42, 190); border: 1px solid #1E293B; "
            "border-top: 3px solid %1; border-radius: 10px; }"
        ).arg(acento));

        auto* lay = new QVBoxLayout(card);
        lay->setContentsMargins(14, 12, 14, 12);
        lay->setSpacing(0);

        auto* t = new QLabel(titulo.toUpper());
        t->setStyleSheet("border: none; color: #94A3B8; font-size: 10px; font-weight: bold;");

        valLbl = new QLabel(inicial);
        valLbl->setStyleSheet("border: none; color: #F8FAFC; font-size: 18px; font-weight: bold;");

        auto* contenido = new QHBoxLayout();
        contenido->setSpacing(10);
        contenido->addWidget(new IconoTarjeta(tipoIcono, QColor(acento), card));
        auto* textos = new QVBoxLayout();
        textos->setSpacing(5);
        textos->addWidget(t);
        textos->addWidget(valLbl);
        contenido->addLayout(textos, 1);
        lay->addLayout(contenido);
        return card;
    }

    void estilizarTabla(QTableWidget* t) {
        t->setStyleSheet(
            "QTableWidget { background: rgba(15, 23, 42, 190); alternate-background-color: rgba(22, 33, 56, 205); "
            "color: #E2E8F0; gridline-color: #1E293B; border: 1px solid #1E293B; border-radius: 8px; font-size: 12px; }"
            "QHeaderView::section { background: #0F172A; color: #34D399; font-weight: bold; padding: 8px; border: none; border-bottom: 1px solid #1E293B; }"
            "QTableWidget::item { padding: 6px; }"
            "QTableWidget::item:selected { background: #065F46; color: #ECFDF5; }"
        );
        t->setAlternatingRowColors(true);
        t->setSelectionBehavior(QAbstractItemView::SelectRows);
        t->setEditTriggers(QAbstractItemView::NoEditTriggers);
        t->verticalHeader()->setVisible(false);
    }

    QWidget* paginaInicio() {
        auto* w = new QWidget();
        w->setStyleSheet("background: transparent;");
        auto* lay = new QVBoxLayout(w);
        lay->setContentsMargins(22, 16, 22, 16);
        lay->setSpacing(12);

        auto* encabezado = new QHBoxLayout();
        auto* tituloPanel = new QVBoxLayout();
        auto* marca = new QLabel("UNEV  /  OPERACIONES");
        marca->setStyleSheet("color: #6EE7B7; font-size: 9px; font-weight: bold; letter-spacing: 1.5px; background: transparent;");
        auto* head = new QLabel("Centro de abastecimiento");
        head->setStyleSheet("font-size: 24px; font-weight: bold; color: #F8FAFC; background: transparent;");
        auto* intro = new QLabel("Seguimiento de compras, proveedores y existencias");
        intro->setStyleSheet("font-size: 11px; color: #91A1AC; background: transparent;");
        tituloPanel->setSpacing(2);
        tituloPanel->addWidget(marca);
        tituloPanel->addWidget(head);
        tituloPanel->addWidget(intro);
        encabezado->addLayout(tituloPanel);
        encabezado->addStretch();
        auto* sello = new QLabel("●  SISTEMA ACTIVO");
        sello->setStyleSheet("color: #6EE7B7; background: rgba(16, 185, 129, 24); border: 1px solid rgba(52, 211, 153, 70); border-radius: 10px; padding: 8px 11px; font-size: 9px; font-weight: bold;");
        encabezado->addWidget(sello, 0, Qt::AlignTop);
        lay->addLayout(encabezado);

        auto* cards = new QHBoxLayout();
        cards->setSpacing(12);
        cards->addWidget(crearTarjeta("#10B981", IconoTarjeta::Tipo::Compras, lblCompras, "Compras Totales", "RD$ 0.00"));
        cards->addWidget(crearTarjeta("#38BDF8", IconoTarjeta::Tipo::Proveedores, lblProveedores, "Proveedores", "0"));
        cards->addWidget(crearTarjeta("#F59E0B", IconoTarjeta::Tipo::Pendientes, lblPendientes, "Pendientes", "0"));
        cards->addWidget(crearTarjeta("#34D399", IconoTarjeta::Tipo::Recibidas, lblRecibidas, "Recibidas", "0"));
        lay->addLayout(cards);

        auto* sub = new QLabel("MOVIMIENTOS RECIENTES");
        sub->setStyleSheet("font-size: 10px; font-weight: bold; letter-spacing: 1px; color: #A7F3D0; background: transparent;");
        lay->addWidget(sub);

        tblInicio = new QTableWidget(0, 5);
        tblInicio->setHorizontalHeaderLabels({"Orden", "Proveedor", "ITBIS 18%", "Total RD$", "Estado"});
        tblInicio->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        estilizarTabla(tblInicio);
        tblInicio->setFixedHeight(220);
        lay->addWidget(tblInicio);

        connect(tblInicio, &QTableWidget::cellClicked, this, [this](int row, int) {
            if (row < 0) return;
            QString cod = tblInicio->item(row, 0)->text();
            QString prov = tblInicio->item(row, 1)->text();
            QString tot = tblInicio->item(row, 3)->text();
            QString est = tblInicio->item(row, 4)->text();
            QMessageBox::information(this, "Detalle de Orden",
                QString("Orden: %1\nProveedor: %2\nTotal: RD$ %3\nEstado: %4").arg(cod, prov, tot, est));
        });

        lay->addWidget(new FlujoAbastecimiento(w));
        return w;
    }

    QWidget* paginaProveedores() {
        auto* w = new QWidget();
        w->setStyleSheet("background: transparent;");
        auto* lay = new QVBoxLayout(w);
        lay->setContentsMargins(22, 20, 22, 20);
        lay->setSpacing(12);

        auto* head = new QLabel("Registro de Proveedores");
        head->setStyleSheet("font-size: 21px; font-weight: bold; color: #F8FAFC; background: transparent;");
        lay->addWidget(head);

        auto* form = new QFormLayout();
        txtProvEmp = new QLineEdit(); txtProvEmp->setPlaceholderText("Nombre de la empresa");
        txtProvRnc = new QLineEdit(); txtProvRnc->setPlaceholderText("RNC único (ej: 131-55443-1)");
        txtProvNom = new QLineEdit(); txtProvNom->setPlaceholderText("Persona de contacto");
        txtProvTel = new QLineEdit(); txtProvTel->setPlaceholderText("Teléfono (809-000-0000)");
        form->addRow("Empresa:", txtProvEmp);
        form->addRow("RNC:", txtProvRnc);
        form->addRow("Contacto:", txtProvNom);
        form->addRow("Teléfono:", txtProvTel);
        lay->addLayout(form);

        auto* acciones = new QHBoxLayout();
        auto* btn = new QPushButton("Guardar Proveedor");
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet("background: #059669; color: white; padding: 9px 16px; font-weight: bold; border-radius: 7px; border: none;");
        auto* btnEditar = new QPushButton("Editar seleccionado");
        btnEditar->setCursor(Qt::PointingHandCursor);
        btnEditar->setStyleSheet("background: #26354F; color: #E2E8F0; padding: 9px 16px; font-weight: bold; border-radius: 7px; border: 1px solid #3B4D63;");
        acciones->addWidget(btn);
        acciones->addWidget(btnEditar);
        acciones->addStretch();
        lay->addLayout(acciones);

        tblProveedores = new QTableWidget(0, 5);
        tblProveedores->setHorizontalHeaderLabels({"ID", "Empresa", "RNC", "Contacto", "Teléfono"});
        tblProveedores->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        estilizarTabla(tblProveedores);
        lay->addWidget(tblProveedores);

        connect(btn, &QPushButton::clicked, this, [this, btn, btnEditar]() {
            if (txtProvEmp->text().trimmed().isEmpty() || txtProvRnc->text().trimmed().isEmpty()) {
                QMessageBox::warning(this, "Validación", "La empresa y el RNC son obligatorios.");
                return;
            }
            const Proveedor proveedor(0, txtProvNom->text().trimmed(), txtProvTel->text().trimmed(),
                                      txtProvRnc->text().trimmed(), txtProvEmp->text().trimmed());
            const bool editando = proveedorEditandoId > 0;
            const bool guardado = editando
                ? db.actualizarProveedor(proveedorEditandoId, proveedor)
                : db.agregarProveedor(proveedor);
            if (guardado) {
                txtProvEmp->clear(); txtProvRnc->clear(); txtProvNom->clear(); txtProvTel->clear();
                proveedorEditandoId = 0;
                btn->setText("Guardar Proveedor");
                btnEditar->setText("Editar seleccionado");
                refrescar();
                QMessageBox::information(this, "Listo", editando ? "Proveedor actualizado." : "Proveedor registrado.");
            } else {
                QMessageBox::critical(this, "Error", "No se guardó. Verifica que el RNC no esté repetido.");
            }
        });

        connect(btnEditar, &QPushButton::clicked, this, [this, btn, btnEditar]() {
            if (proveedorEditandoId > 0) {
                proveedorEditandoId = 0;
                txtProvEmp->clear(); txtProvRnc->clear(); txtProvNom->clear(); txtProvTel->clear();
                btn->setText("Guardar Proveedor");
                btnEditar->setText("Editar seleccionado");
                return;
            }
            const int fila = tblProveedores->currentRow();
            if (fila < 0 || !tblProveedores->item(fila, 0)) {
                QMessageBox::information(this, "Editar proveedor", "Selecciona un proveedor de la tabla.");
                return;
            }
            proveedorEditandoId = tblProveedores->item(fila, 0)->text().toInt();
            txtProvEmp->setText(tblProveedores->item(fila, 1)->text());
            txtProvRnc->setText(tblProveedores->item(fila, 2)->text());
            txtProvNom->setText(tblProveedores->item(fila, 3)->text());
            txtProvTel->setText(tblProveedores->item(fila, 4)->text());
            btn->setText("Actualizar Proveedor");
            btnEditar->setText("Cancelar edición");
            txtProvEmp->setFocus();
        });
        connect(tblProveedores, &QTableWidget::cellDoubleClicked, this,
                [btnEditar](int, int) { btnEditar->click(); });
        return w;
    }

    QWidget* paginaProductos() {
        auto* w = new QWidget();
        w->setStyleSheet("background: transparent;");
        auto* lay = new QVBoxLayout(w);
        lay->setContentsMargins(22, 20, 22, 20);
        lay->setSpacing(12);

        auto* head = new QLabel("Registro de Productos y Existencias");
        head->setStyleSheet("font-size: 21px; font-weight: bold; color: #F8FAFC; background: transparent;");
        lay->addWidget(head);

        auto* form = new QFormLayout();
        txtProdCod = new QLineEdit(); txtProdCod->setPlaceholderText("Código único (ej: PROD-04)");
        txtProdNom = new QLineEdit(); txtProdNom->setPlaceholderText("Descripción del producto");
        spnProdCosto = new QDoubleSpinBox(); spnProdCosto->setRange(1.0, 5000000.0); spnProdCosto->setPrefix("RD$ ");
        spnProdStock = new QSpinBox(); spnProdStock->setRange(0, 100000);
        form->addRow("Código:", txtProdCod);
        form->addRow("Producto:", txtProdNom);
        form->addRow("Costo Unitario:", spnProdCosto);
        form->addRow("Existencia Inicial:", spnProdStock);
        lay->addLayout(form);

        auto* acciones = new QHBoxLayout();
        auto* btn = new QPushButton("Guardar Producto");
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet("background: #059669; color: white; padding: 9px 16px; font-weight: bold; border-radius: 7px; border: none;");
        auto* btnEditar = new QPushButton("Editar seleccionado");
        btnEditar->setCursor(Qt::PointingHandCursor);
        btnEditar->setStyleSheet("background: #26354F; color: #E2E8F0; padding: 9px 16px; font-weight: bold; border-radius: 7px; border: 1px solid #3B4D63;");
        acciones->addWidget(btn);
        acciones->addWidget(btnEditar);
        acciones->addStretch();
        lay->addLayout(acciones);

        tblProductos = new QTableWidget(0, 5);
        tblProductos->setHorizontalHeaderLabels({"ID", "Código", "Producto", "Costo RD$", "Existencias"});
        tblProductos->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        estilizarTabla(tblProductos);
        lay->addWidget(tblProductos);

        connect(btn, &QPushButton::clicked, this, [this, btn, btnEditar]() {
            if (txtProdCod->text().trimmed().isEmpty() || txtProdNom->text().trimmed().isEmpty()) {
                QMessageBox::warning(this, "Validación", "Código y nombre del producto son obligatorios.");
                return;
            }
            const Producto producto(0, txtProdCod->text().trimmed(), txtProdNom->text().trimmed(),
                                    spnProdCosto->value(), spnProdStock->value());
            const bool editando = productoEditandoId > 0;
            const bool guardado = editando
                ? db.actualizarProducto(productoEditandoId, producto)
                : db.agregarProducto(producto);
            if (guardado) {
                txtProdCod->clear(); txtProdNom->clear();
                productoEditandoId = 0;
                btn->setText("Guardar Producto");
                btnEditar->setText("Editar seleccionado");
                refrescar();
                QMessageBox::information(this, "Listo", editando ? "Producto actualizado." : "Producto guardado.");
            } else {
                QMessageBox::critical(this, "Error", "No se guardó. Verifica que el código no esté repetido.");
            }
        });

        connect(btnEditar, &QPushButton::clicked, this, [this, btn, btnEditar]() {
            if (productoEditandoId > 0) {
                productoEditandoId = 0;
                txtProdCod->clear(); txtProdNom->clear();
                spnProdCosto->setValue(1.0);
                spnProdStock->setValue(0);
                btn->setText("Guardar Producto");
                btnEditar->setText("Editar seleccionado");
                return;
            }
            const int fila = tblProductos->currentRow();
            if (fila < 0 || !tblProductos->item(fila, 0)) {
                QMessageBox::information(this, "Editar producto", "Selecciona un producto de la tabla.");
                return;
            }
            productoEditandoId = tblProductos->item(fila, 0)->text().toInt();
            txtProdCod->setText(tblProductos->item(fila, 1)->text());
            txtProdNom->setText(tblProductos->item(fila, 2)->text());
            spnProdCosto->setValue(tblProductos->item(fila, 3)->text().toDouble());
            spnProdStock->setValue(tblProductos->item(fila, 4)->text().toInt());
            btn->setText("Actualizar Producto");
            btnEditar->setText("Cancelar edición");
            txtProdCod->setFocus();
        });
        connect(tblProductos, &QTableWidget::cellDoubleClicked, this,
                [btnEditar](int, int) { btnEditar->click(); });
        return w;
    }

    QWidget* paginaOrdenes() {
        auto* w = new QWidget();
        w->setStyleSheet("background: transparent;");
        auto* lay = new QVBoxLayout(w);
        lay->setContentsMargins(22, 20, 22, 20);
        lay->setSpacing(12);

        auto* head = new QLabel("Generación de Órdenes • Cálculo de Costos e ITBIS (18%)");
        head->setStyleSheet("font-size: 21px; font-weight: bold; color: #F8FAFC; background: transparent;");
        lay->addWidget(head);

        auto* form = new QFormLayout();
        txtOrdCod = new QLineEdit(); txtOrdCod->setPlaceholderText("Código de orden (ej: OC-005)");
        cmbOrdProv = new QComboBox();
        cmbOrdProd = new QComboBox();
        spnOrdCant = new QSpinBox(); spnOrdCant->setRange(1, 10000);
        form->addRow("Código Orden:", txtOrdCod);
        form->addRow("Proveedor:", cmbOrdProv);
        form->addRow("Producto:", cmbOrdProd);
        form->addRow("Cantidad:", spnOrdCant);
        lay->addLayout(form);

        lblCalc = new QLabel("Subtotal: RD$ 0.00  |  ITBIS (18%): RD$ 0.00  |  Total Compra: RD$ 0.00");
        lblCalc->setStyleSheet("background: rgba(6, 78, 59, 190); border: 1px solid #10B981; border-radius: 7px; padding: 10px; font-weight: bold; color: #ECFDF5;");
        lay->addWidget(lblCalc);

        auto* acciones = new QHBoxLayout();
        auto* btn = new QPushButton("Generar Orden de Compra");
        btn->setCursor(Qt::PointingHandCursor);
        btn->setStyleSheet("background: #0284C7; color: white; padding: 9px 16px; font-weight: bold; border-radius: 7px; border: none;");
        auto* btnEditar = new QPushButton("Editar orden seleccionada");
        btnEditar->setCursor(Qt::PointingHandCursor);
        btnEditar->setStyleSheet("background: #26354F; color: #E2E8F0; padding: 9px 16px; font-weight: bold; border-radius: 7px; border: 1px solid #3B4D63;");
        acciones->addWidget(btn);
        acciones->addWidget(btnEditar);
        acciones->addStretch();
        lay->addLayout(acciones);

        tblOrdenes = new QTableWidget(0, 6);
        tblOrdenes->setHorizontalHeaderLabels({"Orden", "Proveedor", "Subtotal", "ITBIS 18%", "Total RD$", "Estado"});
        tblOrdenes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        estilizarTabla(tblOrdenes);
        lay->addWidget(tblOrdenes);

        auto calcFn = [this]() {
            double costo = cmbOrdProd->currentData(Qt::UserRole + 1).toDouble();
            int cant = spnOrdCant->value();
            OrdenCompra temp;
            temp.agregarDetalle({0, "", cant, costo});
            lblCalc->setText(QString("Subtotal: RD$ %1  |  ITBIS (18%): RD$ %2  |  Total Compra: RD$ %3")
                .arg(temp.calcularSubtotal(), 0, 'f', 2)
                .arg(temp.calcularImpuesto(), 0, 'f', 2)
                .arg(temp.calcularTotal(), 0, 'f', 2));
        };

        connect(cmbOrdProd, QOverload<int>::of(&QComboBox::currentIndexChanged), this, calcFn);
        connect(spnOrdCant, QOverload<int>::of(&QSpinBox::valueChanged), this, calcFn);

        connect(btnEditar, &QPushButton::clicked, this, [this]() {
            const int fila = tblOrdenes->currentRow();
            if (fila < 0 || !tblOrdenes->item(fila, 0)) {
                QMessageBox::information(this, "Editar orden", "Selecciona una orden de la tabla.");
                return;
            }

            const int ordenId = tblOrdenes->item(fila, 0)->data(Qt::UserRole).toInt();
            const QString estado = tblOrdenes->item(fila, 5)->text();
            if (estado == "Recibida") {
                QMessageBox::warning(this, "Orden recibida",
                                     "No se puede editar una orden recibida porque ya actualizó las existencias.");
                return;
            }

            DetalleOrden detalle;
            if (!db.obtenerDetalleOrden(ordenId, detalle)) {
                QMessageBox::critical(this, "Error", "No se pudieron cargar los detalles de la orden.");
                return;
            }

            QDialog editor(this);
            editor.setWindowTitle("Editar orden " + tblOrdenes->item(fila, 0)->text());
            editor.setMinimumWidth(420);
            auto* dialogLayout = new QVBoxLayout(&editor);
            auto* editForm = new QFormLayout();
            auto* codigo = new QLineEdit(tblOrdenes->item(fila, 0)->text());
            auto* proveedor = new QComboBox();
            auto* producto = new QComboBox();
            auto* cantidad = new QSpinBox();
            cantidad->setRange(1, 10000);
            cantidad->setValue(detalle.cantidad);

            for (const auto& p : db.obtenerProveedores()) {
                proveedor->addItem(p.getEmpresa(), p.getId());
            }
            for (const auto& p : db.obtenerProductos()) {
                producto->addItem(QString("%1 (RD$ %2)").arg(p.getNombre()).arg(p.getCostoUnitario(), 0, 'f', 2),
                                  p.getId());
            }
            proveedor->setCurrentIndex(proveedor->findData(tblOrdenes->item(fila, 1)->data(Qt::UserRole)));
            producto->setCurrentIndex(producto->findData(detalle.productoId));

            editForm->addRow("Código:", codigo);
            editForm->addRow("Proveedor:", proveedor);
            editForm->addRow("Producto:", producto);
            editForm->addRow("Cantidad:", cantidad);
            dialogLayout->addLayout(editForm);

            auto* botones = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
            botones->button(QDialogButtonBox::Save)->setText("Guardar cambios");
            connect(botones, &QDialogButtonBox::accepted, &editor, &QDialog::accept);
            connect(botones, &QDialogButtonBox::rejected, &editor, &QDialog::reject);
            dialogLayout->addWidget(botones);

            if (proveedor->currentIndex() < 0 || producto->currentIndex() < 0) {
                QMessageBox::warning(this, "Datos incompletos",
                                     "La orden tiene un proveedor o producto que ya no existe.");
                return;
            }
            if (editor.exec() != QDialog::Accepted) return;
            if (codigo->text().trimmed().isEmpty()) {
                QMessageBox::warning(this, "Validación", "El código de orden es obligatorio.");
                return;
            }

            if (db.actualizarOrdenCompra(ordenId, codigo->text(), proveedor->currentData().toInt(),
                                         producto->currentData().toInt(), cantidad->value())) {
                refrescar();
                QMessageBox::information(this, "Listo", "La orden fue actualizada.");
            } else {
                QMessageBox::critical(this, "Error",
                                      "No se pudo actualizar. Revisa si el código ya existe o si la orden fue recibida.");
            }
        });
        connect(tblOrdenes, &QTableWidget::cellDoubleClicked, this,
                [btnEditar](int, int) { btnEditar->click(); });

        connect(btn, &QPushButton::clicked, this, [this]() {
            if (txtOrdCod->text().trimmed().isEmpty() || cmbOrdProv->count() == 0 || cmbOrdProd->count() == 0) {
                QMessageBox::warning(this, "Validación", "Completa el código y selecciona proveedor y producto.");
                return;
            }
            OrdenCompra oc(0, txtOrdCod->text().trimmed(), cmbOrdProv->currentData().toInt(), "Pendiente");
            oc.agregarDetalle({cmbOrdProd->currentData().toInt(), cmbOrdProd->currentText(),
                               spnOrdCant->value(), cmbOrdProd->currentData(Qt::UserRole + 1).toDouble()});
            if (db.crearOrdenCompra(oc)) {
                txtOrdCod->clear();
                refrescar();
                QMessageBox::information(this, "Listo", "Orden de compra generada en estado Pendiente.");
            } else {
                QMessageBox::critical(this, "Error", "Ese código de orden ya existe.");
            }
        });
        return w;
    }

    QWidget* paginaRecepcion() {
        auto* w = new QWidget();
        w->setStyleSheet("background: transparent;");
        auto* lay = new QVBoxLayout(w);
        lay->setContentsMargins(22, 20, 22, 20);
        lay->setSpacing(12);

        auto* head = new QLabel("Recepción de Mercancías y Control de Estado");
        head->setStyleSheet("font-size: 21px; font-weight: bold; color: #F8FAFC; background: transparent;");
        lay->addWidget(head);

        auto* h1 = new QHBoxLayout();
        cmbRecOrden = new QComboBox();
        auto* btnRec = new QPushButton("Recibir Mercancía (Actualizar Existencias)");
        btnRec->setCursor(Qt::PointingHandCursor);
        btnRec->setStyleSheet("background: #059669; color: white; padding: 9px 14px; font-weight: bold; border-radius: 7px; border: none;");
        h1->addWidget(new QLabel("Orden Pendiente:"));
        h1->addWidget(cmbRecOrden, 1);
        h1->addWidget(btnRec);
        lay->addLayout(h1);

        auto* h2 = new QHBoxLayout();
        cmbEstOrden = new QComboBox();
        cmbNuevoEstado = new QComboBox();
        cmbNuevoEstado->addItems({"Pendiente", "Cancelada"});
        auto* btnEst = new QPushButton("Actualizar Estado");
        btnEst->setCursor(Qt::PointingHandCursor);
        btnEst->setStyleSheet("background: #334155; color: #F8FAFC; padding: 9px 14px; font-weight: bold; border-radius: 7px; border: none;");
        h2->addWidget(new QLabel("Control de Estado:"));
        h2->addWidget(cmbEstOrden, 1);
        h2->addWidget(cmbNuevoEstado);
        h2->addWidget(btnEst);
        lay->addLayout(h2);

        tblRecepcion = new QTableWidget(0, 4);
        tblRecepcion->setHorizontalHeaderLabels({"Orden", "Proveedor", "Total RD$", "Estado"});
        tblRecepcion->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        estilizarTabla(tblRecepcion);
        lay->addWidget(tblRecepcion);

        connect(btnRec, &QPushButton::clicked, this, [this]() {
            if (cmbRecOrden->count() == 0) {
                QMessageBox::information(this, "Aviso", "No hay órdenes pendientes por recibir.");
                return;
            }
            if (db.recibirMercancia(cmbRecOrden->currentData().toInt())) {
                refrescar();
                QMessageBox::information(this, "Recepción Completa", "Mercancía recibida y existencias sumadas al inventario.");
            } else {
                QMessageBox::critical(this, "Error de recepción",
                                      "No se pudo recibir la orden. Verifica que siga pendiente y tenga detalles válidos.");
            }
        });

        connect(btnEst, &QPushButton::clicked, this, [this]() {
            if (cmbEstOrden->count() == 0) {
                QMessageBox::information(this, "Estado de orden", "No hay órdenes para actualizar.");
                return;
            }
            if (db.cambiarEstadoOrden(cmbEstOrden->currentData().toInt(), cmbNuevoEstado->currentText())) {
                refrescar();
                QMessageBox::information(this, "Estado Actualizado", "El estado de la orden fue actualizado.");
            } else {
                QMessageBox::warning(this, "No se pudo actualizar",
                                     "Las órdenes recibidas no pueden cambiarse de estado desde esta opción.");
            }
        });

        return w;
    }

    QWidget* paginaReportes() {
        auto* w = new QWidget();
        w->setStyleSheet("background: transparent;");
        auto* lay = new QVBoxLayout(w);
        lay->setContentsMargins(22, 20, 22, 20);
        lay->setSpacing(12);

        auto* head = new QLabel("Reporte Total de Compras por Proveedor");
        head->setStyleSheet("font-size: 21px; font-weight: bold; color: #F8FAFC; background: transparent;");
        lay->addWidget(head);

        tblReportes = new QTableWidget(0, 4);
        tblReportes->setHorizontalHeaderLabels({"Proveedor", "Órdenes", "Total Compras RD$", "Participación"});
        tblReportes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
        estilizarTabla(tblReportes);
        lay->addWidget(tblReportes);
        return w;
    }

    void refrescar() {
        auto provs = db.obtenerProveedores();
        auto prods = db.obtenerProductos();
        auto ords = db.obtenerOrdenes();
        auto reps = db.obtenerComprasPorProveedor();
        double totalGlobal = db.obtenerTotalCompras();

        int pend = 0, rec = 0;
        for (const auto& o : ords) {
            if (o.estado == "Pendiente") pend++;
            else if (o.estado == "Recibida") rec++;
        }

        lblCompras->setText(QString("RD$ %1").arg(totalGlobal, 0, 'f', 2));
        lblProveedores->setText(QString::number(provs.size()));
        lblPendientes->setText(QString::number(pend));
        lblRecibidas->setText(QString::number(rec));

        tblProveedores->setRowCount(provs.size());
        cmbOrdProv->clear();
        for (int i = 0; i < provs.size(); ++i) {
            tblProveedores->setItem(i, 0, new QTableWidgetItem(QString::number(provs[i].getId())));
            tblProveedores->setItem(i, 1, new QTableWidgetItem(provs[i].getEmpresa()));
            tblProveedores->setItem(i, 2, new QTableWidgetItem(provs[i].getRnc()));
            tblProveedores->setItem(i, 3, new QTableWidgetItem(provs[i].getNombre()));
            tblProveedores->setItem(i, 4, new QTableWidgetItem(provs[i].getTelefono()));
            cmbOrdProv->addItem(provs[i].getEmpresa(), provs[i].getId());
        }

        tblProductos->setRowCount(prods.size());
        cmbOrdProd->clear();
        for (int i = 0; i < prods.size(); ++i) {
            tblProductos->setItem(i, 0, new QTableWidgetItem(QString::number(prods[i].getId())));
            tblProductos->setItem(i, 1, new QTableWidgetItem(prods[i].getCodigo()));
            tblProductos->setItem(i, 2, new QTableWidgetItem(prods[i].getNombre()));
            tblProductos->setItem(i, 3, new QTableWidgetItem(QString::number(prods[i].getCostoUnitario(), 'f', 2)));
            tblProductos->setItem(i, 4, new QTableWidgetItem(QString::number(prods[i].getStock())));
            cmbOrdProd->addItem(QString("%1 (RD$ %2)").arg(prods[i].getNombre()).arg(prods[i].getCostoUnitario(), 0, 'f', 2), prods[i].getId());
            cmbOrdProd->setItemData(i, prods[i].getCostoUnitario(), Qt::UserRole + 1);
        }

        tblOrdenes->setRowCount(ords.size());
        tblInicio->setRowCount(ords.size());
        tblRecepcion->setRowCount(ords.size());
        cmbRecOrden->clear();
        cmbEstOrden->clear();

        for (int i = 0; i < ords.size(); ++i) {
            auto* codigoOrden = new QTableWidgetItem(ords[i].codigo);
            codigoOrden->setData(Qt::UserRole, ords[i].id);
            tblOrdenes->setItem(i, 0, codigoOrden);
            auto* empresaProveedor = new QTableWidgetItem(ords[i].proveedor);
            empresaProveedor->setData(Qt::UserRole, ords[i].proveedorId);
            tblOrdenes->setItem(i, 1, empresaProveedor);
            tblOrdenes->setItem(i, 2, new QTableWidgetItem(QString::number(ords[i].subtotal, 'f', 2)));
            tblOrdenes->setItem(i, 3, new QTableWidgetItem(QString::number(ords[i].itbis, 'f', 2)));
            tblOrdenes->setItem(i, 4, new QTableWidgetItem(QString::number(ords[i].total, 'f', 2)));

            QColor colEst = (ords[i].estado == "Recibida") ? QColor("#34D399") :
                            (ords[i].estado == "Pendiente") ? QColor("#FBBF24") : QColor("#F87171");

            auto* e1 = new QTableWidgetItem(ords[i].estado);
            e1->setForeground(colEst);
            tblOrdenes->setItem(i, 5, e1);

            tblInicio->setItem(i, 0, new QTableWidgetItem(ords[i].codigo));
            tblInicio->setItem(i, 1, new QTableWidgetItem(ords[i].proveedor));
            tblInicio->setItem(i, 2, new QTableWidgetItem(QString::number(ords[i].itbis, 'f', 2)));
            tblInicio->setItem(i, 3, new QTableWidgetItem(QString::number(ords[i].total, 'f', 2)));
            auto* e2 = new QTableWidgetItem(ords[i].estado);
            e2->setForeground(colEst);
            tblInicio->setItem(i, 4, e2);

            tblRecepcion->setItem(i, 0, new QTableWidgetItem(ords[i].codigo));
            tblRecepcion->setItem(i, 1, new QTableWidgetItem(ords[i].proveedor));
            tblRecepcion->setItem(i, 2, new QTableWidgetItem(QString::number(ords[i].total, 'f', 2)));
            auto* e3 = new QTableWidgetItem(ords[i].estado);
            e3->setForeground(colEst);
            tblRecepcion->setItem(i, 3, e3);

            cmbEstOrden->addItem(QString("%1 • %2 (%3)").arg(ords[i].codigo, ords[i].proveedor, ords[i].estado), ords[i].id);
            if (ords[i].estado == "Pendiente") {
                cmbRecOrden->addItem(QString("%1 • %2 (RD$ %3)").arg(ords[i].codigo, ords[i].proveedor).arg(ords[i].total, 0, 'f', 2), ords[i].id);
            }
        }

        tblReportes->setRowCount(reps.size());
        for (int i = 0; i < reps.size(); ++i) {
            tblReportes->setItem(i, 0, new QTableWidgetItem(reps[i].empresa));
            tblReportes->setItem(i, 1, new QTableWidgetItem(QString::number(reps[i].cantidadOrdenes)));
            tblReportes->setItem(i, 2, new QTableWidgetItem(QString::number(reps[i].totalComprado, 'f', 2)));

            int pct = (totalGlobal > 0.0) ? static_cast<int>((reps[i].totalComprado / totalGlobal) * 100.0) : 0;
            auto* bar = new QProgressBar();
            bar->setRange(0, 100);
            bar->setValue(pct);
            bar->setFormat(QString("%1%").arg(pct));
            bar->setStyleSheet("QProgressBar { background:#1E293B; border-radius:6px; text-align:center; color:#F8FAFC; font-weight:bold; } "
                               "QProgressBar::chunk { background:#10B981; border-radius:6px; }");
            tblReportes->setCellWidget(i, 3, bar);
        }
    }

public:
    explicit MainWindow(DatabaseManager& database, QWidget* parent = nullptr)
        : QMainWindow(parent), db(database) {
        setWindowTitle("Compras y Proveedores • Norvis Antonio Ruiz Torres (2025-3100231)");
        resize(1100, 680);

        setStyleSheet(
            "QMainWindow { background: #080E1A; color: #F8FAFC; font-family: 'Segoe UI'; }"
            "QLineEdit, QComboBox, QSpinBox, QDoubleSpinBox { background: rgba(15, 23, 42, 230); border: 1px solid #26354F; "
            "border-radius: 7px; padding: 7px 10px; color: #F8FAFC; }"
            "QLineEdit:focus, QComboBox:focus, QSpinBox:focus, QDoubleSpinBox:focus { border: 1px solid #10B981; }"
            "QLabel { color: #E2E8F0; }"
        );

        auto* fondo = new LienzoFondoAnimado(this);
        setCentralWidget(fondo);

        auto* lay = new QHBoxLayout(fondo);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(0);

        menu = new QListWidget();
        menu->setFixedWidth(215);
        menu->addItems({"Inicio", "Proveedores", "Productos", "Órdenes", "Recepción", "Reportes"});
        menu->setItemDelegate(new FocuslessItemDelegate(menu));
        menu->setStyleSheet(
            "QListWidget { background: rgba(11, 18, 32, 240); color: #94A3B8; border: none; border-right: 1px solid #1E293B; padding-top: 16px; font-size: 14px; }"
            "QListWidget::item { padding: 12px 18px; margin: 3px 10px; border-radius: 8px; }"
            "QListWidget::item:hover { background: rgba(16, 185, 129, 30); color: #ECFDF5; }"
            "QListWidget::item:selected { background: #064E3B; color: #34D399; font-weight: bold; }"
        );

        stack = new QStackedWidget();
        stack->setStyleSheet("background: transparent;");
        stack->addWidget(paginaInicio());
        stack->addWidget(paginaProveedores());
        stack->addWidget(paginaProductos());
        stack->addWidget(paginaOrdenes());
        stack->addWidget(paginaRecepcion());
        stack->addWidget(paginaReportes());

        lay->addWidget(menu);
        lay->addWidget(stack, 1);

        connect(menu, &QListWidget::currentRowChanged, this, [this](int idx) {
            stack->setCurrentIndex(idx);
            refrescar();
        });

        menu->setCurrentRow(0);
        refrescar();
    }
};

#include "main.moc"

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);

    DatabaseManager db;
    if (!db.inicializar("compras_proveedores.db")) {
        QMessageBox::critical(nullptr, "Error", "No se pudo inicializar SQLite.");
        return -1;
    }

    LoginDialog login;
    if (login.exec() == QDialog::Accepted) {
        MainWindow win(db);
        win.show();
        return app.exec();
    }

    return 0;
}