
import socket

HOST, PORT = "127.0.0.1", 49500

with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp:
    for data in [b"", b"HELLO", b"ITTOP|1", b"ITTOP|1|HELLO"]:
        udp.sendto(data, (HOST, PORT))
        print("UDP sent:", repr(data))

with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as tcp:
    tcp.settimeout(3)
    try:
        tcp.connect((HOST, PORT))
        incomplete = b"ITTOP|1|MSG|test|tester|incomplete"
        tcp.sendall(incomplete)
        tcp.shutdown(socket.SHUT_WR)
        print("TCP sent: incomplete frame (no newline)")
    except OSError as e:
        print("TCP connection error:", e)
