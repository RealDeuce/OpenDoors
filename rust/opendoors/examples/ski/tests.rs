use super::*;
#[test]
fn steering_collision_and_idle_frames() {
    let mut run = Run::new(1);
    let x = run.player;
    assert_eq!(x, 17);
    run.steer(Key::Left);
    run.steer(Key::Char('d'));
    assert_eq!(run.player, x);
    run.steer(Key::Char('Q'));
    assert_eq!(run.player, x - 1);
    run.steer(Key::Char('w'));
    assert_eq!(run.player, x);
    assert!(run.advance());
    assert_eq!(run.score, 1);
    run.player = 0;
    assert!(!run.advance());
    assert_eq!(run.score, 1);
}
#[test]
fn turns_pause_motion_and_shrinks_move_only_one_edge() {
    let mut run = Run::new(0);
    run.left = 20;
    run.right = 51;
    run.move_course(true, None);
    assert_eq!((run.left, run.right, run.direction), (20, 51, -1));
    run.move_course(false, Some(Side::Left));
    assert_eq!((run.left, run.right), (20, 50));
    run.move_course(false, Some(Side::Right));
    assert_eq!((run.left, run.right), (19, 48));
    for _ in 0..150 {
        run.move_course(false, None);
        assert!(run.left >= 1 && run.right <= 79);
    }
}
