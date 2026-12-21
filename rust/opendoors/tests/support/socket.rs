use std::{
    fs,
    net::{TcpListener, TcpStream},
    time::Duration,
};

/// Transfer the connected endpoint to this disposable child session.
pub fn pair(telnet: bool, encoding: &str, ansi: bool) -> TcpStream {
    let listener = TcpListener::bind(("127.0.0.1", 0)).unwrap();
    let socket = TcpStream::connect(listener.local_addr().unwrap()).unwrap();
    let (peer, _) = listener.accept().unwrap();
    peer.set_read_timeout(Some(Duration::from_secs(3))).unwrap();
    peer.set_nodelay(true).unwrap();
    #[cfg(unix)]
    let handle = std::os::fd::IntoRawFd::into_raw_fd(socket);
    #[cfg(windows)]
    let handle = std::os::windows::io::IntoRawSocket::into_raw_socket(socket);
    if telnet {
        fs::write(
            "door32.sys",
            format!("2\n{handle}\n38400\nBBS\n17\nFixture Caller\nFixture Alias\n42\n60\n1\n3\n"),
        )
        .unwrap();
    } else {
        let graphics = if ansi { "Y" } else { "N" };
        fs::write("BBSDEV.DRP", format!("1.0\nsocket\n{handle}\nFixture Caller\n42\n80\n25\n{graphics}\nN\n1.332\n\n{encoding}\nen-US\nBBS 1.0\nFixture\nOperator\n42\n7\nN\n")).unwrap();
    }
    peer
}
