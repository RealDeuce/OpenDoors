// Hello greets the caller and returns control to the BBS after one key.
package main

import (
	"flag"
	"log"

	"github.com/RealDeuce/OpenDoors/go/opendoors"
)

func main() {
	cfg := opendoors.Config{Program: "Hello", Version: "1.0"}
	cfg.RegisterFlags(flag.CommandLine)
	flag.Parse()
	if err := cfg.Run(hello); err != nil {
		log.Fatal(err)
	}
}

func hello(d *opendoors.Door) error {
	user, err := d.User()
	if err != nil {
		return err
	}
	if err := d.Printf("Hello, %s!\n", user.Name); err != nil {
		return err
	}
	if err := d.Println("Press any key to return to the BBS."); err != nil {
		return err
	}
	_, err = d.ReadKey()
	return err
}
