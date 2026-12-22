mod support;
use opendoors::{
    CommMethod, Destination, Door, Error, FifoTrigger, FlowControl, Result, SerialOptions,
};
use std::{
    io::{Read, Write},
    net::{TcpListener, TcpStream},
    time::Duration,
};

const WAIT: Duration = Duration::from_secs(2);

fn pair() -> Result<(TcpStream, TcpStream)> {
    let listener = TcpListener::bind(("127.0.0.1", 0))?;
    let peer = TcpStream::connect(listener.local_addr()?)?;
    peer.set_read_timeout(Some(WAIT))?;
    Ok((listener.accept()?.0, peer))
}

fn exchange(door: &mut Door, peer: &mut (impl Read + Write)) -> Result<()> {
    peer.write_all(b"J")?;
    assert_eq!(door.read_byte_timeout(WAIT)?, Some(b'J'));
    door.write_raw(b"reply", Destination::Remote, Some(WAIT))
        .unwrap();
    let mut answer = [0; 5];
    peer.read_exact(&mut answer)?;
    assert_eq!(&answer, b"reply");
    Ok(())
}

#[test]
fn child() -> Result<()> {
    let Ok(case) = std::env::var("RUST_DOOR_SCENARIO") else {
        return Ok(());
    };
    let builder = Door::builder().silent();
    match case.as_str() {
        "serial" => {
            let options = SerialOptions {
                address: 0xf123,
                irq: 14,
                flow: FlowControl::RtsCts,
                receive_buffer: 900,
                transmit_buffer: 3700,
                fifo_trigger: FifoTrigger::Fourteen,
                disable_fifo: true,
                disable_fossil: true,
            };
            let (socket, mut peer) = pair()?;
            assert!(matches!(
                Door::builder()
                    .socket(socket)
                    .serial(SerialOptions { irq: 15, ..options })
                    .init(),
                Err(Error::InvalidParameter(_))
            ));
            assert_eq!(peer.read(&mut [0])?, 0);
            assert!(matches!(
                Door::builder().disable_dtr_command("a".repeat(40)).init(),
                Err(Error::InvalidParameter(_))
            ));
            let (socket, mut peer) = pair()?;
            let mut door = builder
                .socket(socket)
                .local()
                .serial(options)
                .disable_dtr_command("~AT|")
                .init()?;
            assert_eq!(peer.read(&mut [0])?, 0);
            let current = door.communications()?;
            assert_eq!(current.method, CommMethod::Local);
            assert_eq!(current.serial, options);
            assert_eq!(current.handle, None);
            assert!(!current.uses_socket);
            assert_eq!(current.disable_dtr_command, "~AT|");
            door.set_disable_dtr_command("é|")?;
            assert!(door.set_disable_dtr_command("AT\0").is_err());
            assert_eq!(door.communications()?.disable_dtr_command, "é|");
            door.finish()?;
        }
        #[cfg(unix)]
        "high-socket" => {
            use std::os::fd::AsRawFd;
            let (socket, mut peer) = pair()?;
            let mut held = Vec::new();
            // Hosts with a lower descriptor limit still run the ordinary
            // socket test and the native boundary case.
            while let Ok(high) = socket.try_clone() {
                if high.as_raw_fd() >= 1024 {
                    drop(held);
                    let mut door = builder.socket(high).init()?;
                    assert!(door.communications()?.handle.unwrap() >= 1024);
                    exchange(&mut door, &mut peer)?;
                    door.finish()?;
                    break;
                }
                held.push(high);
            }
        }
        "socket" | "disconnect" => {
            let (socket, mut peer) = pair()?;
            let mut door = builder.local().socket(socket).init()?;
            let current = door.communications()?;
            assert_eq!(current.method, CommMethod::Socket);
            assert!(current.uses_socket && current.handle.is_some());
            exchange(&mut door, &mut peer)?;
            if case == "disconnect" {
                door.set_carrier_detection(false)?;
                door.set_dtr(false)?;
                assert_eq!(peer.read(&mut [0])?, 0);
                let (mut new, mut other) = pair()?;
                door.finish()?;
                new.write_all(b"X")?;
                other.read_exact(&mut [0])?;
            } else {
                drop(door);
                assert_eq!(peer.read(&mut [0])?, 0);
            }
        }
        #[cfg(unix)]
        "descriptor" => {
            use std::os::{fd::OwnedFd, unix::net::UnixStream};
            let (stream, mut peer) = UnixStream::pair()?;
            peer.set_read_timeout(Some(WAIT))?;
            let mut door = builder
                .drop_file("missing")
                .serial_handle(OwnedFd::from(stream))
                .init()?;
            let current = door.communications()?;
            assert_eq!(current.method, CommMethod::Stdio);
            assert!(!current.uses_socket && current.handle.is_some());
            exchange(&mut door, &mut peer)?;
            door.finish()?;
            assert_eq!(peer.read(&mut [0])?, 0);
        }
        _ => unreachable!(),
    }
    println!("completed");
    Ok(())
}
#[test]
fn owned_transports() {
    let fixture = support::Fixture::new("communications");
    for case in [
        "serial",
        "socket",
        "disconnect",
        #[cfg(unix)]
        "descriptor",
        #[cfg(unix)]
        "high-socket",
    ] {
        support::success(fixture.command(case).env("BBSDEV_DRP", "does-not-exist"));
    }
}
