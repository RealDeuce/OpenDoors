use super::*;
#[test]
fn steering_collision_and_idle_frames() {
    let mut run = Run::new(1);
    let x = run.player;
    run.steer(Key::Left);
    assert_eq!(run.player, x - 1);
    run.steer(Key::Char('d'));
    assert_eq!(run.player, x);
    assert!(run.advance());
    assert_eq!(run.score, 1);
    run.player = 0;
    assert!(!run.advance());
    assert_eq!(run.score, 1);
}
#[test]
fn portable_scores() -> Result<()> {
    let mut scores = Vec::new();
    for points in 1..=20 {
        record(&mut scores, points, "Renée");
    }
    assert_eq!(scores.len(), 15);
    assert_eq!(scores[0].0, 20);
    assert_eq!(parse(&serialize(&scores))?, scores);
    assert!(parse("3\tA\n").is_err());
    assert!(parse("SKI1\nwrong\tA\n").is_err());
    Ok(())
}
