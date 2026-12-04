"""Small HTTPS client with peer verification and bounded status reads."""
import socket
import ssl
import json

class Client:
    def __init__(self, host, token, ca_file):
        if "/" in host or "\r" in host or "\n" in host:
            raise ValueError("API_HOST must be a hostname")
        if "\r" in token or "\n" in token:
            raise ValueError("Invalid token")
        self.host, self.token = host, token
        self.context=ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
        self.context.verify_mode=ssl.CERT_REQUIRED
        self.context.load_verify_locations(cafile=ca_file)

    def post(self, path, value):
        status = self._request_status("POST", path, json.dumps(value).encode())
        if not 200 <= status < 300:
            raise OSError("API HTTP " + str(status))
        return True

    def get_status(self, path):
        return self._request_status("GET", path, b"")

    def _request_status(self, method, path, data):
        address=socket.getaddrinfo(self.host,443,0,socket.SOCK_STREAM)[0][-1]
        raw=socket.socket()
        stream=None
        try:
            raw.settimeout(8)
            raw.connect(address)
            stream=self.context.wrap_socket(raw,server_hostname=self.host)
            header=(method+" /api/"+path+" HTTP/1.1\r\nHost: "+self.host+
                    "\r\nAuthorization: Bearer "+self.token+
                    "\r\nContent-Type: application/json\r\nConnection: close\r\nContent-Length: "+str(len(data))+"\r\n\r\n").encode()
            payload=header+data
            written=0
            while written<len(payload):
                n=stream.write(payload[written:])
                if not n:
                    raise OSError("Short HTTPS write")
                written+=n
            line=bytearray()
            while len(line)<256:
                b=stream.read(1)
                if not b:
                    raise OSError("Empty HTTPS response")
                line.extend(b)
                if b==b"\n":
                    break
            return int(bytes(line).split(b" ")[1])
        finally:
            if stream:
                stream.close()
            else:
                raw.close()
