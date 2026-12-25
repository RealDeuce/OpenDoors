// Hello displays two lines and returns control to the BBS after one key.
package main

import (
	"flag"
	"log"

	"github.com/RealDeuce/OpenDoors/v6/go/opendoors"
)

func main() {
	cfg := opendoors.ConfigEx{Config: opendoors.Config{Program: "Hello", Version: "1.0"}}
	cfg.RegisterFlags(flag.CommandLine)
	flag.Parse()
	if err := cfg.Run(hello); err != nil {
		log.Fatal(err)
	}
}

func hello(d *opendoors.Door) error {
	// PrintMarkup preserves the original C door's LF-CR line endings.
	// Use Println for ordinary Go text, including text supplied by callers.
	if err := d.PrintMarkup("Hello world! This is a very simple OpenDoors program.\n\r" +
		"Press any key to return to the BBS!\n\r"); err != nil {
		return err
	}
	// Returning from the callback lets Run shut down the door.
	_, err := d.ReadKey()
	return err
}
