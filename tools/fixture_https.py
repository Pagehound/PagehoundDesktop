"""Keep fixture HTTP servers on loopback, including on IPv6-first systems."""
from contextlib import contextmanager, ExitStack
from http.server import ThreadingHTTPServer
import socket
import ssl
import sys
from threading import Thread


class FixtureServer(ThreadingHTTPServer):
    def handle_error(self, request, client_address):
        error = sys.exc_info()[1]
        # A client rejecting a certificate or range may close during a read
        # or response write. Protocol checks and request counts still apply.
        if isinstance(error, (ConnectionError, ssl.SSLError)):
            return
        self.errors.append(error)
        super().handle_error(request, client_address)


class IPv6Server(FixtureServer):
    address_family = socket.AF_INET6


@contextmanager
def loopback(root, handler, handshakes=None):
    context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    context.load_cert_chain(root / "cert.pem", root / "key.pem")
    if handshakes is not None:
        def record_hello(client, name, _context):
            handshakes.append((client.getpeername()[0], name))
        context.set_servername_callback(record_hello)
    errors = []
    with ExitStack() as stack:
        server = stack.enter_context(FixtureServer(("127.0.0.1", 0), handler))
        servers = [server]
        if socket.has_ipv6:
            try:
                servers.append(stack.enter_context(IPv6Server(("::1", server.server_port), handler)))
            except OSError:
                pass  # IPv6 may be disabled for this process.
        for listener in servers:
            listener.errors = errors
            listener.socket = context.wrap_socket(listener.socket, server_side=True)
            Thread(target=listener.serve_forever, daemon=True).start()
            stack.callback(listener.shutdown)
        yield server.server_port
    if errors:
        raise RuntimeError("Loopback server failed") from errors[0]
