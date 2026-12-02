# Sistema de Compras

Aplicación de escritorio en C++/Qt y versión web para publicar en GitHub Pages. La versión web usa Supabase para login y datos compartidos; GitHub Pages solo aloja los archivos estáticos.

## Preparar el backend de Supabase

1. Crea un proyecto en Supabase.
2. En **SQL Editor**, ejecuta el contenido de `supabase-schema.sql`.
3. En **Project Settings → API**, copia el **Project URL** y la clave pública **anon**. En `supabase-config.js`, pega esos valores en `url` y `anonKey`.

   **No uses ni publiques la clave `service_role`.** La clave `anon` está diseñada para estar en la aplicación web; el acceso a los datos se limita con las políticas RLS del esquema.
4. En **Authentication → Sign In / Providers**, habilita Email y activa **Confirm email** para exigir que las cuentas confirmen su dirección.
5. Supabase necesita un servidor SMTP propio para editar las plantillas en el plan Free. Configúralo en **Authentication → Emails → SMTP Settings**; luego edita **Confirm sign up** y **Reset password** para mostrar el código `{{ .Token }}`. Sin SMTP personalizado, Supabase envía sus plantillas predeterminadas con enlaces; la aplicación también acepta esos enlaces.
6. Para Google/Gmail, crea un cliente OAuth web en Google Cloud y configura sus credenciales en **Authentication → Sign In / Providers → Google** de Supabase. Autoriza como URI de retorno `https://tdvrwkkqywmkcjgvofgl.supabase.co/auth/v1/callback`. Nunca pongas secretos de OAuth en `supabase-config.js` ni en GitHub.
7. En **Authentication → URL Configuration**, configura como URL del sitio `https://sgta74825-spec.github.io/Sistema01/` y permite esa URL como destino de redirección. Para probar en local, permite también `http://localhost:8766/**` y `http://127.0.0.1:8766/**`.
8. Mantén **Confirm email** activo. Después de verificar su correo, cualquier usuario registrado por Google o por correo y contraseña recibe acceso al sistema y a los datos compartidos. En proyectos Supabase ya creados, ejecuta `supabase-public-access.sql` en **SQL Editor** para dejar de exigir la antigua lista de autorización. Solo usuarios autenticados pueden acceder; el acceso anónimo permanece bloqueado.
## Publicar en GitHub Pages

1. Sube a la raíz del repositorio `index.html`, `styles.css`, `app.js`, `supabase-config.js`, `supabase-schema.sql`, `supabase-public-access.sql` y `README.md`. Conserva también `login_ambient.wav`, que usa el login.
2. En GitHub abre **Settings → Pages**.
3. En **Build and deployment**, elige **Deploy from a branch**, selecciona `main` y la carpeta `/(root)`, y guarda.
4. Espera a que termine el despliegue. La página cargará desde el archivo `index.html`.

La aplicación inicia con el catálogo vacío. Cualquier usuario autenticado puede registrar proveedores, productos y órdenes. No subas archivos `.db`, carpetas `debug`/`release`, ni credenciales `service_role`.

## Funciones web

- Inicio con totales y órdenes recientes.
- El panel muestra el nombre del perfil autenticado y conserva la posición y los formularios al cambiar de apartado.
- Música ambiental que puede activarse al interactuar con el login y controlarse desde el panel; el audio continúa al cambiar de sección y las animaciones de entrada se redujeron para evitar cortes.
- Registro y edición de proveedores y productos.
- Creación y edición de órdenes con cálculo de ITBIS de 18%.
- Recepción transaccional de mercancía y actualización del inventario.
- Cambio entre estados pendiente y cancelada; las órdenes recibidas quedan protegidas.
- Reporte de compras por proveedor.
- Acceso y registro por correo y contraseña o Google/Gmail. Google solicita elegir una cuenta; cualquier cuenta con correo verificado accede automáticamente.
- Confirmación del correo y recuperación de contraseña por código (requiere SMTP personalizado y las plantillas `{{ .Token }}`); también acepta los enlaces de las plantillas predeterminadas de Supabase y permite reenviar los correos.
- **Activar por correo** reenvía un código de confirmación a una cuenta pendiente y permite verificarlo; no crea cuentas. Para códigos de seis dígitos, configura SMTP y la plantilla `Confirm sign up` con `{{ .Token }}`.
- El formulario **Crear mi cuenta** permite registrarse con Google o con correo y contraseña; el acceso real requiere Supabase y verificar el correo.
- En `localhost` sin backend, `admin / 1234` abre un modo de prueba con datos ficticios; las altas, ediciones y recepciones se guardan solo en el navegador y no aparecen en GitHub Pages. Usa **Restablecer datos** para volver al ejemplo inicial.
